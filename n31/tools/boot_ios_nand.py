#!/usr/bin/env python3
"""Untethered Read-Only NAND iOS Launcher for iPod nano 7G (HFS+ & FAT32 volumes).

Flow (100% read-only NAND access -- ZERO writes to Nano NAND flash!):
  1. Resolves /Volumes/iPod/ios<ver>.img's exact partition-relative 4 KiB extents
     via macOS F_LOG2PHYS_EXT (HFS+ formatted iPods) or direct FAT32 cluster-chain
     parsing (FAT32 formatted iPods).
  2. Reads live RetailOS L2V (0x08d0d1c8) & VFL good-bank bitmap (0x08d0a578)
     strictly read-only via FastNano.read() and translates every 4 KiB block of
     the image into compact contiguous (img_lba4k, count4k, vpn_start, ftl_lba0)
     physical extents.
  3. Packs the CRC32-verified manifest into xnu_n31_ios<ver>_nand.bin
     via xboot/pack_bundle.py.
  4. Chainloads U-Boot DFU -> uploads the kernel bundle -> launches XNU!
     Once launched, iOS runs directly from internal NAND -- you can unplug USB
     immediately or monitor live EP0 logs/FB.
"""
import argparse
import fcntl
import os
from pathlib import Path
import struct
import subprocess
import sys
import time
import zlib
import usb.core

N31 = Path(__file__).resolve().parent.parent
REPO = N31.parent
BUILD = REPO / "build"
sys.path.insert(0, str(N31 / "chainloader"))
sys.path.insert(0, str(N31 / "tools"))
from host_chainload import FastNano
import ipod_vol
import n31_usb_blk_server

FTL_DISK_LBA0 = 0x0C040  # FTL 4 KiB LBA of disk0 block 0 (Apple_partition_map)
MANIFEST_MAGIC = 0x4E31334E  # "N31N"
MANIFEST_VER = 1
WPOOL_MAGIC = 0x5731334E     # "N31W"
WPOOL_VER = 1
WPOOL_MAX_SB = 128
RETAIL_RESERVE_FREE_SB = 8   # Always leave >= 8 free SBs untouched for RetailOS GC margin


def get_volume_info(vol_path: Path) -> tuple[int, str, str]:
    """Return (partition_offset_4k, fs_personality, device_node) for HFS+ or FAT32 iPod volumes."""
    out = subprocess.check_output(["diskutil", "info", str(vol_path)], text=True)
    part_off = 0
    fs_type = "HFS+"
    dev_node = ""
    for line in out.splitlines():
        if "Partition Offset:" in line:
            parts = line.split("Partition Offset:")[1].strip().split()
            nbytes = int(parts[0])
            assert nbytes % 4096 == 0, f"Unaligned partition offset {nbytes}"
            part_off = nbytes // 4096
        elif "Type (Bundle):" in line:
            val = line.split("Type (Bundle):")[1].strip().lower()
            if "msdos" in val or "fat" in val:
                fs_type = "FAT32"
            elif "hfs" in val:
                fs_type = "HFS+"
        elif "Device Node:" in line:
            dev_node = line.split("Device Node:")[1].strip()
    return part_off, fs_type, dev_node


def get_file_extents_4k(path: Path) -> tuple[int, list[tuple[int, int, int]]]:
    """Return (file_size_bytes, list of (img_lba4k, count4k, part_lba4k)).
    Works on both HFS+ and FAT32 formatted iPod volumes via F_LOG2PHYS_EXT (65)
    with automatic fallback to F_LOG2PHYS (49) when a filesystem omits EXT."""
    st = os.stat(path)
    size = st.st_size
    assert size > 0 and size % 4096 == 0, f"Image size {size} must be 4 KiB aligned"
    extents = []
    fd = os.open(path, os.O_RDONLY)
    try:
        pos = 0
        use_legacy_l2p = False
        while pos < size:
            if not use_legacy_l2p:
                try:
                    buf = bytearray(struct.pack("<Iqq", 0, size - pos, pos))
                    res = fcntl.fcntl(fd, 65, buf)  # F_LOG2PHYS_EXT
                    _flags, contig, devoff = struct.unpack("<Iqq", res)
                    if contig <= 0:
                        raise RuntimeError(f"F_LOG2PHYS_EXT returned contig={contig} at pos={pos}")
                except OSError:
                    use_legacy_l2p = True
                    continue
            else:
                os.lseek(fd, pos, os.SEEK_SET)
                buf = bytearray(struct.pack("<Iqq", 0, 0, 0))
                res = fcntl.fcntl(fd, 49, buf)  # F_LOG2PHYS
                _flags, _contig, devoff = struct.unpack("<Iqq", res)
                contig = 4096
            assert devoff % 4096 == 0, f"Unaligned devoff {devoff}"
            take = min(contig, size - pos)
            assert take % 4096 == 0, f"Unaligned extent length {take}"
            img_lba4k = pos // 4096
            cnt4k = take // 4096
            part_lba4k = devoff // 4096
            if extents and extents[-1][0] + extents[-1][1] == img_lba4k and extents[-1][2] + extents[-1][1] == part_lba4k:
                prev = extents[-1]
                extents[-1] = (prev[0], prev[1] + cnt4k, prev[2])
            else:
                extents.append((img_lba4k, cnt4k, part_lba4k))
            pos += take
    finally:
        os.close(fd)
    return size, extents


def get_fat32_extents_4k(n: FastNano, part_lba_off: int, filename: str) -> tuple[int, list[tuple[int, int, int]]]:
    """Parse a FAT32 partition directly over SCSI READ(10) and return
    (file_size_bytes, list of (img_lba4k, count4k, part_lba4k)) for a root-directory file.
    Works on FAT32-formatted iPods where macOS msdosfs rejects F_LOG2PHYS_EXT."""
    bpb = n.read_lba(part_lba_off, 1, 4096)
    bytes_per_sec = struct.unpack_from("<H", bpb, 11)[0]
    sec_per_clus = bpb[13]
    rsvd_secs = struct.unpack_from("<H", bpb, 14)[0]
    num_fats = bpb[16]
    fat_sz_32 = struct.unpack_from("<I", bpb, 36)[0]
    root_clus = struct.unpack_from("<I", bpb, 44)[0]
    if bytes_per_sec not in (512, 1024, 2048, 4096) or sec_per_clus == 0 or fat_sz_32 == 0:
        raise RuntimeError(f"Invalid FAT32 BPB at LBA 0x{part_lba_off:x}: bps={bytes_per_sec}, spc={sec_per_clus}, fatsz={fat_sz_32}")
    clus_bytes = bytes_per_sec * sec_per_clus
    if clus_bytes % 4096 != 0:
        raise RuntimeError(f"FAT32 cluster size {clus_bytes} is not 4 KiB aligned")
    clus_4k = clus_bytes // 4096
    fat_byte_off = rsvd_secs * bytes_per_sec
    data_byte_off = (rsvd_secs + num_fats * fat_sz_32) * bytes_per_sec
    if fat_byte_off % 4096 != 0 or data_byte_off % 4096 != 0:
        raise RuntimeError(f"FAT32 offsets not 4 KiB aligned: fat=0x{fat_byte_off:x} data=0x{data_byte_off:x}")
    fat_lba4k_rel = fat_byte_off // 4096
    data_lba4k_rel = data_byte_off // 4096
    fat_cache: dict[int, bytes] = {}

    def next_clus(c: int) -> int:
        blk = (c * 4) // 4096
        if blk not in fat_cache:
            fat_cache[blk] = n.read_lba(part_lba_off + fat_lba4k_rel + blk, 1, 4096)
        val = struct.unpack_from("<I", fat_cache[blk], (c * 4) % 4096)[0] & 0x0FFFFFFF
        return val

    def clus_to_part_lba4k(c: int) -> int:
        return data_lba4k_rel + (c - 2) * clus_4k

    # Walk directory path components (e.g. 'iOS/iOS 6.img' or 'ios6.img'; supports 8.3 & VFAT LFN)
    def lookup_in_dir(dir_clus: int, want_name: str) -> tuple[int, int]:
        want_lower = want_name.lower()
        c = dir_clus
        visited = 0
        lfn_parts: dict[int, str] = {}
        while 2 <= c < 0x0FFFFFF8 and visited < 4096:
            visited += 1
            raw = n.read_lba(part_lba_off + clus_to_part_lba4k(c), clus_4k, 4096)
            for off in range(0, len(raw), 32):
                ent = raw[off:off + 32]
                if ent[0] == 0x00:
                    return 0, 0
                if ent[0] == 0xE5:
                    lfn_parts.clear()
                    continue
                attr = ent[11]
                if attr == 0x0F:
                    seq = ent[0] & 0x1F
                    if ent[0] & 0x40:
                        lfn_parts.clear()
                    chars = []
                    for pos in (1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30):
                        u = struct.unpack_from("<H", ent, pos)[0]
                        if u in (0x0000, 0xFFFF):
                            break
                        chars.append(chr(u))
                    lfn_parts[seq] = "".join(chars)
                    continue
                if attr & 0x08:  # volume label
                    lfn_parts.clear()
                    continue
                s_name = ent[0:8].decode("latin1").rstrip(" ")
                s_ext = ent[8:11].decode("latin1").rstrip(" ")
                short_name = f"{s_name}.{s_ext}" if s_ext else s_name
                long_name = "".join(lfn_parts[k] for k in sorted(lfn_parts)) if lfn_parts else ""
                lfn_parts.clear()
                if short_name.lower() == want_lower or long_name.lower() == want_lower:
                    hi = struct.unpack_from("<H", ent, 20)[0]
                    lo = struct.unpack_from("<H", ent, 26)[0]
                    return (hi << 16) | lo, struct.unpack_from("<I", ent, 28)[0]
            c = next_clus(c)
        return 0, 0

    parts = [p for p in filename.replace("\\", "/").split("/") if p]
    cur_clus = root_clus
    file_size = 0
    for idx, comp in enumerate(parts):
        fc, fs = lookup_in_dir(cur_clus, comp)
        if fc < 2:
            raise RuntimeError(f"Path '{filename}' not found on FAT32 (missing '{comp}')")
        cur_clus = fc
        file_size = fs
    first_clus = cur_clus

    if first_clus < 2 or file_size == 0:
        raise RuntimeError(f"File '{filename}' not found in FAT32 volume")
    assert file_size % 4096 == 0, f"Image size {file_size} must be 4 KiB aligned"

    extents: list[tuple[int, int, int]] = []
    need_4k = file_size // 4096
    got_4k = 0
    c = first_clus
    while got_4k < need_4k and 2 <= c < 0x0FFFFFF8:
        take = min(clus_4k, need_4k - got_4k)
        p_lba = clus_to_part_lba4k(c)
        if extents and extents[-1][0] + extents[-1][1] == got_4k and extents[-1][2] + extents[-1][1] == p_lba:
            prev = extents[-1]
            extents[-1] = (prev[0], prev[1] + take, prev[2])
        else:
            extents.append((got_4k, take, p_lba))
        got_4k += take
        c = next_clus(c)
    if got_4k != need_4k:
        raise RuntimeError(f"FAT32 cluster chain truncated for '{filename}': {got_4k}/{need_4k} 4K blks")
    return file_size, extents


def build_manifest(img_on_ipod: Path, out_manifest: Path, mount_root: Path | None = None,
                   force_v2: bool = False) -> tuple[int, int]:
    vol_path = mount_root if mount_root is not None else img_on_ipod.parent
    part_lba_off, fs_type, _dev_node = get_volume_info(vol_path)
    ftl_part_base = FTL_DISK_LBA0 + part_lba_off
    part_paths = ipod_vol.image_part_paths(img_on_ipod)
    if not part_paths:
        raise RuntimeError(f"Image not found: {img_on_ipod}")

    file_exts: list[tuple[int, int, int]] | None = None
    img_size = 0
    if fs_type != "FAT32":
        try:
            merged: list[tuple[int, int, int]] = []
            lba_base = 0
            for pp in part_paths:
                psz, pexts = get_file_extents_4k(pp)
                for ilba, cnt, plba in pexts:
                    gi = lba_base + ilba
                    if merged and merged[-1][0] + merged[-1][1] == gi and merged[-1][2] + merged[-1][1] == plba:
                        prev = merged[-1]
                        merged[-1] = (prev[0], prev[1] + cnt, prev[2])
                    else:
                        merged.append((gi, cnt, plba))
                lba_base += psz // 4096
                img_size += psz
            file_exts = merged
        except OSError:
            fs_type = "FAT32"
            img_size = 0

    print("[1/5] Opening live RetailOS session (100% read-only)...")
    n = FastNano()
    if file_exts is None:
        merged = []
        lba_base = 0
        for pp in part_paths:
            rel = str(pp.relative_to(vol_path)) if mount_root is not None else pp.name
            psz, pexts = get_fat32_extents_4k(n, part_lba_off, rel)
            for ilba, cnt, plba in pexts:
                gi = lba_base + ilba
                if merged and merged[-1][0] + merged[-1][1] == gi and merged[-1][2] + merged[-1][1] == plba:
                    prev = merged[-1]
                    merged[-1] = (prev[0], prev[1] + cnt, prev[2])
                else:
                    merged.append((gi, cnt, plba))
            lba_base += psz // 4096
            img_size += psz
        file_exts = merged
    if img_size < 100 * 1024 * 1024:
        raise RuntimeError(f"{img_on_ipod} is only {img_size // 1048576} MiB (truncated)! Recopy and eject first.")
    total_4k = img_size // 4096
    print(f"[2/5] {img_on_ipod}: {img_size // 1048576} MiB ({total_4k} 4K blks), "
          f"{fs_type} extents={len(file_exts)}, FTL part base=0x{ftl_part_base:x}")
    print("      Reading live RetailOS L2V + VFL tables...")
    l2v = struct.unpack("<16I", n.read(0x08D0D1C8, 64))
    (num_trees, roots_ptr, _, _ver, _, _,
     span_node_bits, idx_node_bits, span_leaf_bits, vpn_leaf_bits,
     unmap_lo, unmap_hi, pool_ptr) = l2v[:13]
    roots_raw = n.read(roots_ptr, num_trees * 6)

    vfl_raw = n.read(0x08D0A1F0, 288)
    vfl_ctx = struct.unpack_from("<64I", vfl_raw, 0)
    num_ces         = vfl_ctx[0xB4 // 4]
    dies_per_ce     = vfl_ctx[0xB8 // 4]
    num_banks       = vfl_ctx[0xBC // 4]
    die_blocks      = vfl_ctx[0xC0 // 4]
    pages_per_block = vfl_ctx[0xC8 // 4]
    die_bits        = vfl_ctx[0xCC // 4]
    page_bits       = vfl_ctx[0xD0 // 4]
    block_bits      = vfl_ctx[0xD4 // 4]
    vblk_pages      = vfl_ctx[0xE0 // 4]
    sects_per_page  = vfl_ctx[0xE4 // 4]
    bm_stride       = (num_banks + 7) // 8
    ce_tbl          = struct.unpack_from("<4H", vfl_raw, 0xF8)
    ce_map          = [ce_tbl[i] if (i < num_ces and ce_tbl[i] < 8) else i for i in range(4)]
    bm_ptr = struct.unpack("<I", n.read(0x08D0A578, 4))[0]
    bitmap = n.read(bm_ptr, die_blocks * bm_stride)

    def bm_all_good(sb: int) -> bool:
        base = sb * bm_stride
        for b in range(num_banks):
            if (bitmap[base + (b >> 3)] & (1 << (b & 7))) == 0:
                return False
        return True

    # Read entire L2V node pool in bulk chunks (only ~256-512 KiB!) -> blazing fast!
    # First discover max node index referenced on demand with a 64 KiB block cache.
    chunk_cache: dict[int, bytes] = {}
    CHUNK_SZ = 16384  # 256 nodes per USB read (64B each)

    def get_node(idx: int) -> bytes:
        idx_base = idx & ~255
        if idx_base not in chunk_cache:
            chunk_cache[idx_base] = n.read(pool_ptr + (idx_base << 6), CHUNK_SZ)
        off = (idx - idx_base) << 6
        return chunk_cache[idx_base][off:off + 64]

    def l2v_lookup(lba: int) -> tuple[int, int]:
        tree = lba >> 15
        target = lba & 0x7FFF
        root_idx = struct.unpack_from("<H", roots_raw, tree * 6)[0]
        if root_idx == 0xFFFF:
            return (unmap_hi, 32768 - target)
        is_node, val, pos, span = 1, root_idx, 0, 32768
        while is_node:
            node = get_node(val)
            off, tail = 0, 64
            found = False
            while off <= tail - 4:
                w = struct.unpack_from("<I", node, off)[0]
                if w == 0xFFFFFFFF:
                    break
                c_node = w & 1
                has_ext = (w >> 1) & 1
                if c_node:
                    c_val = (w >> 2) & ((1 << idx_node_bits) - 1)
                    sbits = span_node_bits
                    sp = (w >> (idx_node_bits + 2)) & ((1 << sbits) - 1)
                else:
                    c_val = (w >> 2) & ((1 << vpn_leaf_bits) - 1)
                    sbits = span_leaf_bits
                    sp = (w >> (vpn_leaf_bits + 2)) & ((1 << sbits) - 1)
                if has_ext:
                    tail -= 2
                    sp += struct.unpack_from("<H", node, tail)[0] << sbits
                sp += 1
                if target < pos + sp:
                    is_node, val, span = c_node, c_val, sp
                    found = True
                    break
                pos += sp
                off += 4
            if not found:
                raise RuntimeError(f"L2V node {val:#x} exhausted for lba={lba:#x}")
        ofs = target - pos
        vpn = (val + ofs) if val < unmap_lo else unmap_hi
        return (vpn, span - ofs)

    # Resolve self-test LBA (first 4K block of ios4.img itself!)
    test_ftl_lba = ftl_part_base + file_exts[0][2]
    test_vpn, _ = l2v_lookup(test_ftl_lba)
    assert test_vpn < unmap_lo, f"First block of {img_on_ipod} is unmapped in L2V?!"

    # Walk all file extents -> FTL physical VPN runs
    nand_extents: list[tuple[int, int, int, int]] = []
    for img_lba, cnt4k, part_lba in file_exts:
        cur_img = img_lba
        cur_ftl = ftl_part_base + part_lba
        rem = cnt4k
        while rem > 0:
            vpn, run = l2v_lookup(cur_ftl)
            take = min(rem, run)
            # Merge adjacent contiguous VPN+FTL runs
            if nand_extents:
                pi, pc, pv, pf = nand_extents[-1]
                if (pi + pc == cur_img and pf + pc == cur_ftl and
                        ((pv < unmap_lo and vpn < unmap_lo and pv + pc == vpn) or
                         (pv >= unmap_lo and vpn >= unmap_lo))):
                    nand_extents[-1] = (pi, pc + take, pv, pf)
                else:
                    nand_extents.append((cur_img, take, vpn, cur_ftl))
            else:
                nand_extents.append((cur_img, take, vpn, cur_ftl))
            cur_img += take
            cur_ftl += take
            rem -= take

    print(f"[2/5] Resolved {total_4k} 4K blocks into {len(nand_extents)} physical VPN extents "
          f"(read {len(chunk_cache) * CHUNK_SZ // 1024} KiB of L2V pool; test_vpn=0x{test_vpn:x} lba=0x{test_ftl_lba:x})")

    use_v1 = (
        not force_v2 and
        die_blocks <= 1088 and num_ces == 2 and dies_per_ce == 2 and num_banks == 4 and
        bm_stride == 1 and sects_per_page == 4 and page_bits == 8 and block_bits == 11 and
        ce_map[0] == 0 and ce_map[1] == 1
    )
    if use_v1:
        bm_padded = bitmap + b"\x00" * (1088 - len(bitmap))
    else:
        bm_pad_len = (len(bitmap) + 3) & ~3
        bm_padded = bitmap + b"\x00" * (bm_pad_len - len(bitmap))
    full_bm_tag = ((1 << num_banks) - 1) if num_banks < 8 else 0xFF
    band_slots = vblk_pages * sects_per_page
    ext_blob = bytearray()
    for img_lba, cnt4k, vpn, ftl_lba in nand_extents:
        ext_blob += struct.pack("<4I", img_lba, cnt4k, vpn, ftl_lba)

    # Read live RetailOS sFTL free superblock pool (100% read-only) for persistent sFTL writes
    wpool_blob = bytearray()
    try:
        num_ftl_sublk = struct.unpack("<H", n.read(0x08D0A318, 2))[0]
        reported_lba  = struct.unpack("<I", n.read(0x08D0A6BC, 4))[0]
        write_seq     = struct.unpack("<Q", n.read(0x08D0B3F0, 8))[0]
        stream_sbs = set()
        for si in range(3):
            for ofs in (0x14, 0x18):
                sb_val = struct.unpack("<I", n.read(0x08D0B3F8 + si * 0x40 + ofs, 4))[0]
                if sb_val < num_ftl_sublk:
                    stream_sbs.add(sb_val)
        sftl_sb_ptr = struct.unpack("<I", n.read(0x08D0BDCC, 4))[0]
        if (0x40 <= num_ftl_sublk <= die_blocks and
                0x00040000 <= reported_lba <= 0x04000000 and
                write_seq > 0 and
                0x08000000 <= sftl_sb_ptr < 0x0C000000):
            sb_raw = n.read(sftl_sb_ptr, num_ftl_sublk * 12)
            # Free-pool superblock states (1 = erased; 2, 9 = requires erase)
            cands = []
            type_hist = {}
            for sb in range(num_ftl_sublk):
                stype, _, live_cnt, erases = struct.unpack_from("<BBHH", sb_raw, sb * 12)
                type_hist[stype] = type_hist.get(stype, 0) + 1
                if (sb >= 4 and stype in (1, 2, 9) and live_cnt == 0 and
                        sb not in stream_sbs and sb < die_blocks and bm_all_good(sb)):
                    needs_erase = 1
                    cands.append((needs_erase, erases, sb))
            cands.sort()
            # Always keep RETAIL_RESERVE_FREE_SB (8) free superblocks untouched for RetailOS!
            if len(cands) > RETAIL_RESERVE_FREE_SB:
                granted = cands[:-RETAIL_RESERVE_FREE_SB][:WPOOL_MAX_SB]
            else:
                granted = []
            start_seq = (write_seq + 0x10000) & 0xFFFFFFFFFFFF
            entries = bytearray()
            for needs_erase, _erases, sb in granted:
                entries += struct.pack("<HBB", sb, needs_erase, full_bm_tag)
            body = struct.pack(
                "<4I",
                start_seq & 0xFFFFFFFF,
                (start_seq >> 32) & 0xFFFFFFFF,
                reported_lba,
                len(granted),
            ) + entries
            wcrc = zlib.crc32(body) & 0xFFFFFFFF
            wpool_blob += struct.pack(
                "<8I",
                WPOOL_MAGIC,
                WPOOL_VER,
                start_seq & 0xFFFFFFFF,
                (start_seq >> 32) & 0xFFFFFFFF,
                reported_lba,
                len(granted),
                wcrc,
                0,
            ) + entries
            pool_mb = (len(granted) * band_slots * 4) // 1024
            print(f"[2/5] RetailOS FTL: seq=0x{write_seq:x} "
                  f"reported_lba=0x{reported_lba:x} active_streams={sorted(stream_sbs)} "
                  f"free_cands={len(cands)} -> granted {len(granted)} SBs ({pool_mb} MiB) to XNU "
                  f"(reserved {min(len(cands), RETAIL_RESERVE_FREE_SB)} for RetailOS)")
            print(f"[2/5] FTL SB type histogram: {dict(sorted(type_hist.items()))}")
        else:
            print(f"[2/5] WARN: sFTL sanity check failed (num_sublk={num_ftl_sublk} rep_lba=0x{reported_lba:x} ptr=0x{sftl_sb_ptr:x}); RO-only manifest")
    except Exception as e:
        print(f"[2/5] WARN: sFTL free-SB scan failed ({e}); RO-only manifest")

    crc = zlib.crc32(bm_padded + ext_blob) & 0xFFFFFFFF
    if use_v1:
        hdr = struct.pack(
            "<12I",
            MANIFEST_MAGIC,
            MANIFEST_VER,
            img_size // 512,
            len(nand_extents),
            vblk_pages,
            sects_per_page,
            die_blocks,
            unmap_lo,
            crc,
            test_vpn,
            test_ftl_lba,
            1 | (2 if wpool_blob else 0),
        )
    else:
        hdr = struct.pack(
            "<13IH10B4B3I",
            MANIFEST_MAGIC,
            2,
            img_size // 512,
            len(nand_extents),
            vblk_pages,
            sects_per_page,
            die_blocks,
            unmap_lo,
            crc,
            test_vpn,
            test_ftl_lba,
            1 | (2 if wpool_blob else 0),
            len(bm_padded),
            pages_per_block,
            num_ces,
            dies_per_ce,
            num_banks,
            bm_stride,
            page_bits,
            block_bits,
            die_bits,
            4,
            8,
            0,
            ce_map[0], ce_map[1], ce_map[2], ce_map[3],
            (1 << 16) | (5 << 8),
            0,
            0,
        )
    blob = hdr + bm_padded + ext_blob + wpool_blob
    if len(blob) > 0x80000:
        raise RuntimeError(f"Manifest exceeds 512 KiB window ({len(blob)} bytes)")
    out_manifest.write_bytes(blob)
    print(f"[2/5] Wrote {out_manifest} (v{1 if use_v1 else 2}, {len(blob)} bytes, CRC32=0x{crc:08x}, wpool={len(wpool_blob)} B)")
    return len(nand_extents), len(blob)


def wait_usb(vid: int, pid: int, timeout: float, label: str):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        dev = usb.core.find(idVendor=vid, idProduct=pid)
        if dev is not None:
            return dev
        time.sleep(0.25)
    raise RuntimeError(f"Timed out waiting for {label} ({vid:04x}:{pid:04x})")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--os", choices=["1", "2", "3", "4", "4.3.5", "435", "5", "6", "7", "8", "9", "10"], default="6",
                    help="Target iOS version to boot from <iPod>/iOS/iOS <ver>.img (default: 6)")
    ap.add_argument("--disk", default=None, help="Target iPod disk or mount (e.g. /dev/disk45 or '/Volumes/iPod 1')")
    ap.add_argument("--ipod-img", type=Path, default=None,
                    help="Override rootfs image path on iPod (default: <iPod>/iOS/iOS <ver>.img)")
    ap.add_argument("--kernel", type=Path,
                    default=BUILD / "xnu-obj/DEVELOPMENT_ARM_S5L8740_N31/mach_kernel")
    ap.add_argument("--bootargs", default=None,
                    help="Override kernel bootargs (default auto-selects ios4=1 for 1-4.3.5 and ios4=0 for 5-10)")
    ap.add_argument("--native", dest="native", action="store_true", default=True,
                    help="Run iOS at native 240x432 zero-copy panel resolution (DEFAULT)")
    ap.add_argument("--scaled", dest="native", action="store_false",
                    help="Fallback to 320x576 software-downscaled mode")
    ap.add_argument("--primary-565", dest="primary_565", action="store_true", default=True,
                    help="Use native 16-bpp RGB565 ('L565') primary scanout surface (DEFAULT; halves FB bandwidth)")
    ap.add_argument("--primary-bgra", dest="primary_565", action="store_false",
                    help="Fallback to 32-bpp BGRA primary scanout surface")
    ap.add_argument("--rw-mode", choices=["off", "test", "on"], default="on",
                    help="Persistent sFTL NAND writes: off (RO+COW), test (non-destructive pad-page self-test), on (live persistent RW, default)")
    ap.add_argument("--verbose", action="store_true", help="Show verbose boot log instead of Apple logo")
    ap.add_argument("--manifest-v2", action="store_true", help="Force version 2 dynamic-geometry manifest even on legacy 1088-block NAND")
    ap.add_argument("--manifest", type=Path, default=None)
    ap.add_argument("--bundle", type=Path, default=None)
    ap.add_argument("--monitor", type=float, default=35.0,
                    help="Seconds to passively monitor USB EP0 logs/FB after launch (0 to exit immediately)")
    ap.add_argument("--fb", type=Path, default=None)
    args = ap.parse_args()
    os_ver = ipod_vol.normalize_os_ver(args.os)
    xnu_ver = ipod_vol.xnu_ios_ver_int(os_ver)
    tag = os_ver.replace(".", "_")

    nanoapps = ipod_vol.find_nanoapps_dir(REPO, auto_clone=False)
    vol = ipod_vol.select_ipod_volume(disk_spec=args.disk, prefer_with_ios=True, timeout=25.0, nanoapps_dir=nanoapps, interactive=True)
    mount: Path = vol["mount"]

    if args.ipod_img is None:
        resolved = ipod_vol.resolve_ipod_img(mount, os_ver)
        args.ipod_img = resolved if resolved is not None else (mount / "iOS" / ipod_vol.ipod_img_name(os_ver))
    if args.manifest is None:
        args.manifest = BUILD / f"ios_{tag}_nand_manifest.bin"
    if args.bundle is None:
        args.bundle = BUILD / f"xnu_n31_ios_{tag}_nand.bin"
    if args.fb is None:
        args.fb = BUILD / f"hw_ios_{tag}_nand_live.png"
    if args.bootargs is None:
        ios4_flag = 1 if os_ver in ("1", "2", "3", "4", "4.3.5") else 0
        args.bootargs = f"rd=disk0 serial=3 debug=0x144 ios4={ios4_flag}"
    if "ios_ver=" not in args.bootargs:
        args.bootargs = args.bootargs + f" ios_ver={xnu_ver}"
    if os_ver in ("6", "7", "8", "9", "10") and "fips_mode=" not in args.bootargs:
        args.bootargs = args.bootargs + " fips_mode=0"
    if args.native and "n31_native=" not in args.bootargs:
        args.bootargs = args.bootargs + " n31_native=1"
    if args.primary_565 and os_ver not in ("1", "8", "9", "10") and "n31_primary_565=" not in args.bootargs:
        args.bootargs = args.bootargs + " n31_primary_565=1"
    if "n31_nand_rw=" not in args.bootargs:
        rw_val = {"off": 0, "on": 1, "test": 2}[args.rw_mode]
        args.bootargs = args.bootargs + f" n31_nand_rw={rw_val}"
    if args.verbose and "n31_verbose=" not in args.bootargs:
        args.bootargs = args.bootargs + " n31_verbose=1"

    os.sync()

    if not args.ipod_img.exists():
        sys.exit(f"Image not found on iPod volume: {args.ipod_img}")

    # Verify HFS+ volume header size <= total file size (across split parts if any)
    fsize = ipod_vol.image_total_bytes(args.ipod_img)
    with open(args.ipod_img, "rb") as hf:
        hf.seek(1024)
        vh = hf.read(64)
    if len(vh) >= 48 and vh[0:2] in (b"H+", b"HX"):
        blk_sz, total_blks = struct.unpack(">II", vh[40:48])
        hfs_bytes = blk_sz * total_blks
        if fsize < hfs_bytes:
            sys.exit(
                f"ERROR: {args.ipod_img} is truncated ({fsize} B < HFS+ volume {hfs_bytes} B, "
                f"missing {(hfs_bytes - fsize) // (1024 * 1024)} MiB)! Refusing to boot."
            )

    BUILD.mkdir(parents=True, exist_ok=True)
    build_manifest(args.ipod_img, args.manifest, mount_root=mount, force_v2=args.manifest_v2)

    print("[3/5] Packing XNU + NAND manifest bundle...")
    subprocess.run([
        sys.executable, str(N31 / "xboot/pack_bundle.py"),
        "--kernel", str(args.kernel),
        "--manifest", str(args.manifest),
        "--bootargs", args.bootargs,
        "--out", str(args.bundle),
    ], check=True)

    print("[4/5] Chainloading U-Boot DFU (zero-touch)...")
    subprocess.run([sys.executable, str(N31 / "chainloader/host_chainload.py"), "--boot"], check=True)
    wait_usb(0x05AC, 0xFF00, 20.0, "U-Boot DFU")

    print(f"[5/5] Uploading {args.bundle.name} ({args.bundle.stat().st_size / 1048576:.2f} MiB) via DFU alt 0 -> 0x09e00000...")
    subprocess.run([
        sys.executable, str(N31 / "tools/nano_dfu.py"),
        "download", "--alt", "0", "--detach", str(args.bundle),
    ], check=True)
    print("[5/5] XNU launched directly from internal NAND (untethered, ZERO NAND writes)!")

    if args.monitor <= 0:
        return

    print(f"[MON] Waiting for passive USB EP0 telemetry (05ac:1293 / 05ac:1337) for {args.monitor:.0f}s...")
    dev = None
    t_wait = time.monotonic() + 25.0
    while time.monotonic() < t_wait:
        for pid in (0x1293, 0x1337):
            d = usb.core.find(idVendor=0x05AC, idProduct=pid)
            if d is not None:
                dev = d
                print(f"[MON] Connected USB 05ac:{pid:04x}")
                break
        if dev is not None:
            break
        time.sleep(0.25)
    if dev is None:
        print("[MON] No passive EP0 seen within 25s")
        return

    log_cursor = 0
    t_end = time.monotonic() + args.monitor
    while time.monotonic() < t_end:
        try:
            n31_usb_blk_server.read_telemetry(dev)
            log_cursor = n31_usb_blk_server.dump_kernel_log(dev, max_bytes=65536, start_off=log_cursor)
        except Exception as e:
            print(f"[MON] EP0 note: {e}")
            break
        time.sleep(3.0)

    try:
        n31_usb_blk_server.dump_framebuffer(dev, args.fb)
    except Exception as e:
        print(f"[MON] FB dump note: {e}")


if __name__ == "__main__":
    main()

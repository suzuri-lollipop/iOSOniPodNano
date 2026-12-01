#!/usr/bin/env python3
"""n31_dmg — pure-Python Apple DMG (old UDIF) + encrcdsa (vfdecrypt) reader.

Windows-port replacement for the macOS-only `vfdecrypt` C tool + `hdiutil`.
Verified against Apple's encrypted iPod2,1 4.2.1 rootfs DMG (038-0014-002.dmg):

  encrcdsa header: magic@0, AES block size u32@52, data size u64@56,
    data offset u64@64.  Per-chunk IV = first 16 bytes of
    HMAC-SHA1(hmac_key[20], BE32(chunk_index)); AES-128-CBC with key[0:16].
    (36-byte key blob = 16-byte AES key + 20-byte HMAC key.)

  UDIF trailer: 'koly' at EOF-512; DataForkOffset u64@24, mSeek u32@36 (XML
    plist offset; plist spans to the trailer because mCount@40==0).
  XML plist: resource-fork.blkx[].Data = 'mish' blob:
    FirstSector u64@8, SectorCount u64@16, DataStart u64@24, BlockSize u32@32,
    RunCount u32@200, runs @204 stride 40: type u32@0, OutSeq u32@4,
    OutOff u64@8, OutSize u64@16, InOff u64@24, InSize u64@32.
  Output file position = DataForkOffset + DataStart + InOff
    (no +0x200: dmg2img's extra offset is wrong for this layout — verified
    against the zlib stream at the first RAW/ZLIB run).

Only ZERO/RAW/ZLIB chunk types are needed for iOS restore DMGs.
"""
from __future__ import annotations

import hashlib
import hmac
import plistlib
import struct
import sys
import zlib
from pathlib import Path

BT_ZERO = 0x00000000
BT_RAW = 0x00000001
BT_IGNORE = 0x00000002
BT_ZLIB = 0x80000005
BT_TERM = 0xFFFFFFFF
ROOTFS_VFDECRYPT_KEY = (
    "519ec112b4af0a65eab6ea65b222c5b7f605ce52ad9195640e3309de58dd54ab0a0c9607"
)


def vfdecrypt_file(src, dst, key_hex=ROOTFS_VFDECRYPT_KEY, progress=None):
    """Decrypt an encrcdsa (Voyager/fvde) DMG in streaming fashion."""
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

    key = bytes.fromhex(key_hex)
    if len(key) != 36:
        raise ValueError(f"key blob must be 36 bytes, got {len(key)}")
    src, dst = Path(src), Path(dst)
    with open(src, "rb") as fi:
        hdr = fi.read(256)
        if hdr[:8] != b"encrcdsa":
            raise ValueError(f"not an encrcdsa image: {hdr[:8]!r}")
        bs = struct.unpack_from(">I", hdr, 52)[0]
        datasize = struct.unpack_from(">Q", hdr, 56)[0]
        dataoff = struct.unpack_from(">Q", hdr, 64)[0]
        fi.seek(dataoff)
        left = datasize
        chunk = 0
        with open(dst, "wb") as fo:
            while left > 0:
                want = min(left, bs)
                padded = (want + 15) & ~15
                buf = fi.read(padded)
                if not buf:
                    break
                mac = hmac.new(key[16:36], struct.pack(">I", chunk),
                               hashlib.sha1).digest()
                dec = Cipher(algorithms.AES(key[:16]),
                             modes.CBC(mac[:16])).decryptor()
                out = dec.update(buf) + dec.finalize()
                take = min(left, len(out))
                fo.write(out[:take])
                left -= take
                chunk += 1
                if progress and chunk % 2048 == 0:
                    progress(datasize - left, datasize)
    return dst


def udif_uncompress(dmg, out, progress=None):
    """Expand an old-UDIF (zlib/RAW/ZERO chunks) image to raw bytes."""
    dmg, out = Path(dmg), Path(out)
    with open(dmg, "rb") as f:
        size = f.seek(0, 2)
        f.seek(size - 512)
        tr = f.read(512)
        if tr[:4] != b"koly":
            raise ValueError("no koly trailer — not an old UDIF image")
        data_fork_off = struct.unpack_from(">Q", tr, 24)[0]
        xml_off = struct.unpack_from(">I", tr, 36)[0]  # mSeek
        xml_len = (size - 512) - xml_off
        f.seek(xml_off)
        pl = plistlib.loads(f.read(xml_len))
        entries = []
        for e in pl.get("resource-fork", {}).get("blkx", []):
            blob = e["Data"]
            entries.append((blob, e.get("Name", "?")))

        written = 0
        total = None
        with open(out, "wb") as fo:
            for blob, name in entries:
                if blob[:4] != b"mish":
                    continue
                first_sec, sec_cnt = struct.unpack_from(">QQ", blob, 8)
                data_start = struct.unpack_from(">Q", blob, 24)[0]
                run_count = struct.unpack_from(">I", blob, 200)[0]
                if total is None:
                    total = first_sec * 512 + sec_cnt * 512
                print(f"  udif blk {name!r}: sectors {first_sec}+{sec_cnt} "
                      f"({sec_cnt * 512 // 1048576} MiB, {run_count} runs)")
                for r in range(run_count):
                    ro = 204 + r * 40
                    rtype = struct.unpack_from(">I", blob, ro)[0]
                    if rtype == BT_TERM:
                        break
                    o_off, o_size, i_off, i_size = struct.unpack_from(
                        ">QQQQ", blob, ro + 8)
                    fo.seek(first_sec * 512 + o_off * 512)
                    if rtype in (BT_ZERO, BT_IGNORE):
                        fo.write(b"\x00" * (o_size * 512))
                    elif rtype == BT_RAW:
                        f.seek(data_fork_off + data_start + i_off)
                        fo.write(f.read(i_size))
                    elif rtype == BT_ZLIB:
                        f.seek(data_fork_off + data_start + i_off)
                        fo.write(zlib.decompressobj(15).decompress(
                            f.read(i_size)))
                    else:
                        raise ValueError(
                            f"unsupported UDIF chunk type {rtype:#x} "
                            "(bz2/lzfse/udco not needed for iOS rootfs)")
                    written += o_size * 512
                    if progress and r % 200 == 0:
                        progress(written, total)
        if progress and total:
            progress(total, total)
    return out


def extract_hfs_partition(raw_disk, out):
    """Slice the Apple_HFS(A) partition out of an APM disk image."""
    import shutil

    raw_disk, out = Path(raw_disk), Path(out)
    with open(raw_disk, "rb") as f:
        hdr = f.read(16384)
    if hdr[1024:1026] in (b"H+", b"HX"):
        shutil.copyfile(raw_disk, out)
        return out
    start = cnt = 0
    for blk in range(1, 32):
        off = blk * 512
        if len(hdr) < off + 80 or hdr[off:off + 2] != b"PM":
            break
        ptype = hdr[off + 48:off + 80].split(b"\x00", 1)[0]
        if ptype in (b"Apple_HFS", b"Apple_HFSX"):
            start, cnt = struct.unpack_from(">II", hdr, off + 8)
            break
    if not start or not cnt:
        raise ValueError(f"APM Apple_HFS partition not found in {raw_disk}")
    print(f"  APM Apple_HFS: start={start} count={cnt} "
          f"({cnt * 512 // 1048576} MiB)")
    with open(raw_disk, "rb") as fi, open(out, "wb") as fo:
        fi.seek(start * 512)
        rem = cnt * 512
        while rem:
            chunk = fi.read(min(rem, 4 << 20))
            if not chunk:
                break
            fo.write(chunk)
            rem -= len(chunk)
    return out


def decrypt_rootfs_from_ipsw(ipsw, dmg_name, out_hfs, work_dir,
                             progress=None):
    """IPSW -> encrypted DMG -> decrypted UDIF -> raw -> HFS partition."""
    import zipfile

    work = Path(work_dir)
    work.mkdir(parents=True, exist_ok=True)
    enc = work / dmg_name
    if not enc.is_file():
        with zipfile.ZipFile(ipsw) as zf:
            zf.extract(dmg_name, work)
    dec = work / "rootfs_dec.dmg"
    if not dec.is_file():
        vfdecrypt_file(enc, dec, ROOTFS_VFDECRYPT_KEY, progress)
    raw = work / "rootfs_raw.img"
    if not raw.is_file():
        udif_uncompress(dec, raw, progress)
    if not out_hfs.is_file():
        extract_hfs_partition(raw, out_hfs)
    return Path(out_hfs)

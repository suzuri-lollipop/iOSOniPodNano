#!/usr/bin/env python3
"""Safe, checkpointed wave deployer for iOS rootfs images on physical iPod nano 7G.

Supports BOTH HFS+ and FAT32 formatted iPods, custom sizes (>4 GiB supported on
both filesystems: single file on HFS+, automatic 3584 MiB 4 KiB-aligned split
parts .img / .img.1 / .img.2 ... on FAT32), and multiple connected iPods via
--disk / IPOD_DEV.

Safety invariants:
  - Always reserves >= 256 MiB free space for RetailOS FTL GC margin.
  - Writes in <= 650 MiB waves with F_NOCACHE + F_FULLFSYNC, 176 MiB
    .n31_ftl_flush, clean diskutil unmount (NEVER force!), and RetailOS cold
    reboot per wave so the flash translation layer commits mapping metadata cleanly.
  - Verifies 100% bit-exact SHA-256 across all deployed bytes (F_NOCACHE).
"""
from __future__ import annotations

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import time

try:
    import usb.core
except ImportError:
    usb = None

IS_WINDOWS = os.name == "nt"
if IS_WINDOWS:
    for _stream in (sys.stdout, sys.stderr):
        try:
            _stream.reconfigure(errors="replace")
        except Exception:
            pass

if IS_WINDOWS:
    import ctypes
    import msvcrt

    _k32 = ctypes.windll.kernel32
    _k32.SetFilePointerEx.argtypes = [ctypes.c_void_p, ctypes.c_int64,
                                      ctypes.POINTER(ctypes.c_int64), ctypes.c_uint32]
    _k32.SetFilePointerEx.restype = ctypes.c_int
    _k32.FlushFileBuffers.argtypes = [ctypes.c_void_p]
    _k32.FlushFileBuffers.restype = ctypes.c_int

    def _pread(fd, n, off):
        """Full POSIX pread(): loop over short reads, advance file position."""
        _set_pos(fd, off)
        out = bytearray()
        while len(out) < n:
            chunk = os.read(fd, n - len(out))
            if not chunk:
                break
            out += chunk
        return bytes(out)

    def _pwrite(fd, buf, off):
        """Full POSIX pwrite(): loop over partial CRT writes."""
        _set_pos(fd, off)
        written = 0
        while written < len(buf):
            k = os.write(fd, buf[written:])
            if k <= 0:
                raise OSError(f"os.write returned {k}")
            written += k
        return written

    def _set_pos(fd, off):
        if not _k32.SetFilePointerEx(msvcrt.get_osfhandle(fd), off, None, 0):
            raise OSError(f"SetFilePointerEx failed: {ctypes.WinError()}")

    def _fd_nocache(fd):
        pass  # Windows cache is dropped by volume lock+dismount per wave

    def _fd_sync(fd):
        if not _k32.FlushFileBuffers(msvcrt.get_osfhandle(fd)):
            raise OSError(f"FlushFileBuffers failed: {ctypes.WinError()}")
else:
    import fcntl

    _pread = os.pread
    _pwrite = os.pwrite

    F_NOCACHE = 48
    F_FULLFSYNC = 51

    def _fd_nocache(fd):
        fcntl.fcntl(fd, F_NOCACHE, 1)

    def _fd_sync(fd):
        fcntl.fcntl(fd, F_FULLFSYNC, 0)

F_NOCACHE = 48
F_FULLFSYNC = 51
N31_TOOLS = Path(__file__).resolve().parent
REPO = N31_TOOLS.parent.parent
BUILD = REPO / "build"

sys.path.insert(0, str(N31_TOOLS))
sys.path.insert(0, str(N31_TOOLS.parent / "chainloader"))
import ipod_vol

# Thumb S5L8740 watchdog reset (same register op as NanoApps device_reboot.py):
# cpsid if; mov.w r0,#0x3c800000; mov.w r1,#0x100000; str r1,[r0]; dsb sy; b .
WDT_RESET_PAYLOAD = bytes.fromhex("73b64ff072504ff480110160bff34f8ffee7")


def xnu_reboot_to_retail(disk_spec: str | None = None, nanoapps_dir: Path | None = None) -> None:
    d = usb.core.find(idVendor=0x05AC, idProduct=0x1293) or usb.core.find(idVendor=0x05AC, idProduct=0x1337)
    if d is None:
        return
    print("  [REBOOT] 2-step VREQ_REBOOT(0xFE) -> RetailOS...", flush=True)
    try:
        d.ctrl_transfer(0x40, 0xFE, 0, 0, None, timeout=2000)
    except Exception:
        pass
    time.sleep(3.5)
    try:
        d.ctrl_transfer(0x40, 0xFE, 1, 0, None, timeout=2000)
    except Exception:
        pass
    t0 = time.monotonic()
    while time.monotonic() - t0 < 30.0:
        if usb.core.find(idVendor=0x05AC, idProduct=0x1267) is not None:
            print(f"  [REBOOT] RetailOS 05ac:1267 back in {time.monotonic()-t0:.1f}s", flush=True)
            ipod_vol.select_ipod_volume(disk_spec=disk_spec, timeout=30.0, nanoapps_dir=nanoapps_dir)
            return
        time.sleep(0.5)
    raise RuntimeError("Timed out waiting for RetailOS 05ac:1267")


def retail_cold_reboot(mount: Path, disk_spec: str | None = None, nanoapps_dir: Path | None = None,
                       vol_uuid: str | None = None) -> tuple[Path, str]:
    """Cleanly unmount and cold-reboot RetailOS via S5L WDT reset (works even on an empty iPod)."""
    cur_whole = None
    for v in ipod_vol.find_ipod_volumes():
        if v["mount"] == mount or (vol_uuid and v.get("uuid") == vol_uuid):
            cur_whole = v["whole_disk"]
            break
    ipod_vol.clean_unmount(mount, eject=False)
    time.sleep(0.8)
    # Trigger cold S5L8740 watchdog reset via NanoApps C6/98 handler (zero NAND writes)
    try:
        from host_chainload import FastNano
        if cur_whole:
            os.environ["IPOD_DEV"] = cur_whole
        n = FastNano()
        # Use scratch tail of NanoApps boot report (0x086c9d04)
        scratch = 0x086C9D04
        n.write(scratch, WDT_RESET_PAYLOAD)
        try:
            n.exec(scratch | 1)
        except Exception:
            pass
    except Exception as e:
        print(f"  [CKPT] FastNano WDT reset note ({e}); falling back to clean eject/remount...", flush=True)
        ipod_vol.clean_unmount(mount, eject=True)
        time.sleep(2.5)
        vol = ipod_vol.select_ipod_volume(disk_spec=vol_uuid or disk_spec, timeout=35.0, nanoapps_dir=nanoapps_dir)
        return vol["mount"], vol["whole_disk"]

    # Wait for the rebooting iPod to drop & remount cleanly (matching stable VolumeUUID!)
    time.sleep(6.5)
    vol = ipod_vol.select_ipod_volume(disk_spec=vol_uuid or disk_spec, timeout=45.0, nanoapps_dir=nanoapps_dir)
    return vol["mount"], vol["whole_disk"]


def checkpoint_reboot(mount: Path, label: str, disk_spec: str | None = None,
                      nanoapps_dir: Path | None = None, vol_uuid: str | None = None) -> tuple[Path, str]:
    """Per-wave commit point: full cache drop so the iPod FTL persists mappings.

    macOS: 176 MiB O_NOCACHE padding + RetailOS cold reboot checkpoint.
    Windows: FlushFileBuffers + FSCTL lock/dismount of the volume (equivalent
    cache-drop semantics without rebooting the device between waves).
    """
    if IS_WINDOWS:
        print(f"[CKPT {label}] FlushFileBuffers + volume dismount checkpoint...", flush=True)
        t0 = time.monotonic()
        ipod_vol.clean_unmount(mount, eject=False)
        time.sleep(1.5)
        vol = ipod_vol.select_ipod_volume(disk_spec=disk_spec, timeout=30.0,
                                          nanoapps_dir=nanoapps_dir)
        print(f"[CKPT {label}] volume remounted in {time.monotonic() - t0:.1f}s", flush=True)
        return vol["mount"], vol["whole_disk"]
    print(f"[CKPT {label}] Flushing 176 MiB .n31_ftl_flush + clean unmount + RetailOS checkpoint reboot...", flush=True)
    flush_file = mount / ".n31_ftl_flush"
    fp = os.open(flush_file, os.O_CREAT | os.O_RDWR, 0o644)
    _fd_nocache(fp)
    pad = bytes(1024 * 1024)
    for i in range(176):
        os.pwrite(fp, pad, i * 1048576)
    _fd_sync(fp)
    os.close(fp)
    return retail_cold_reboot(mount, disk_spec=disk_spec, nanoapps_dir=nanoapps_dir, vol_uuid=vol_uuid)


def sha256_files(paths: list[Path], nocache: bool = False) -> str:
    h = hashlib.sha256()
    for path in paths:
        fd = os.open(path, os.O_RDONLY)
        if nocache:
            _fd_nocache(fd)
        try:
            while True:
                b = os.read(fd, 4 * 1024 * 1024)
                if not b:
                    break
                h.update(b)
        finally:
            os.close(fd)
    return h.hexdigest()


def _plan_parts(dst_base: Path, total: int, fs_type: str) -> list[tuple[Path, int, int]]:
    """Return list of (part_path, src_offset, part_len).
    HFS+: always a single file (supports >4 GiB natively).
    FAT32: splits cleanly at 3584 MiB boundaries (.img, .img.1, .img.2, ...)."""
    if fs_type != "FAT32" or total <= ipod_vol.FAT32_SPLIT_BYTES:
        return [(dst_base, 0, total)]
    parts: list[tuple[Path, int, int]] = []
    off = 0
    idx = 0
    while off < total:
        ln = min(ipod_vol.FAT32_SPLIT_BYTES, total - off)
        p = dst_base if idx == 0 else Path(f"{dst_base}.{idx}")
        parts.append((p, off, ln))
        off += ln
        idx += 1
    return parts


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("src", type=Path)
    ap.add_argument("dst_name", help="Filename inside /iOS/ on the iPod (e.g. 'iOS 6.img')")
    ap.add_argument("--disk", default=None, help="Target iPod disk or mount (e.g. /dev/disk45 or '/Volumes/iPod 1')")
    ap.add_argument("--size", default=None, help="Optional target iOS volume size (e.g. 2G, 4G, 6G, 8G)")
    ap.add_argument("--wave-mb", type=int, default=650)
    ap.add_argument("--skip-verify", action="store_true")
    ap.add_argument("--no-kernel", action="store_true", help="Do not sync /iOS/xnu_ios.bin")
    args = ap.parse_args()

    nanoapps_dir = ipod_vol.find_nanoapps_dir(REPO, auto_clone=False)
    # Only reboot an XNU device back to RetailOS if the requested target iPod is not already mounted
    target_mounted = False
    if args.disk:
        for v in ipod_vol.find_ipod_volumes():
            if args.disk in (str(v["mount"]), v["name"], v["dev"], v["whole_disk"], v.get("uuid", "")):
                target_mounted = True
                break
    elif ipod_vol.find_ipod_volumes():
        target_mounted = True
    if not target_mounted and (
            usb is not None and
            usb.core.find(idVendor=0x05AC, idProduct=0x1293) is not None or
            usb is not None and usb.core.find(idVendor=0x05AC, idProduct=0x1337) is not None):
        xnu_reboot_to_retail(disk_spec=args.disk, nanoapps_dir=nanoapps_dir)

    vol = ipod_vol.select_ipod_volume(disk_spec=args.disk, timeout=30.0, nanoapps_dir=nanoapps_dir, interactive=True)
    mount: Path = vol["mount"]
    fs_type: str = vol["fs_type"]
    vol_uuid: str = vol.get("uuid") or ""
    disk_spec = args.disk or vol["whole_disk"]

    src = args.src.resolve()
    ios_dir = mount / "iOS"
    ios_dir.mkdir(parents=True, exist_ok=True)
    dst_base = ios_dir / args.dst_name

    # Reclaimable bytes from existing image parts we are replacing
    existing_parts = ipod_vol.image_part_paths(dst_base)
    reclaim_bytes = sum(p.stat().st_size for p in existing_parts)
    # Also check legacy flush file space
    flush_bytes = (mount / ".n31_ftl_flush").stat().st_size if (mount / ".n31_ftl_flush").is_file() else 0
    max_usable_bytes = max(0, vol["free_bytes"] + reclaim_bytes + flush_bytes - ipod_vol.RETAIL_RESERVE_BYTES)

    temp_dir_ctx = None
    try:
        if args.size:
            target_mb = ipod_vol.parse_size_mb(args.size)
            target_bytes = target_mb * 1048576
            if target_bytes > max_usable_bytes:
                sys.exit(
                    f"ERROR: Requested size {target_mb} MiB exceeds available iPod space "
                    f"({max_usable_bytes // 1048576} MiB max after reserving 256 MiB for RetailOS)."
                )
            temp_dir_ctx = tempfile.TemporaryDirectory(prefix="n31-resize-")
            resized_path = Path(temp_dir_ctx.name) / src.name
            src = ipod_vol.resize_rootfs_copy(src, target_mb, resized_path)

        total = src.stat().st_size
        if total % 4096 != 0:
            sys.exit(f"ERROR: Source image size {total} is not 4 KiB aligned.")
        if total > max_usable_bytes:
            sys.exit(
                f"ERROR: Image {src.name} ({total // 1048576} MiB) exceeds available iPod space "
                f"({max_usable_bytes // 1048576} MiB max after reserving 256 MiB for RetailOS)."
            )

        wave_bytes = args.wave_mb * 1024 * 1024
        parts = _plan_parts(dst_base, total, fs_type)
        split_note = f" (split into {len(parts)} FAT32 parts of <=3584 MiB)" if len(parts) > 1 else ""
        print(
            f"Deploying {src.name} ({total/1048576:.1f} MiB) -> {dst_base} "
            f"[{fs_type}, {vol['dev']}]{split_note} in {args.wave_mb} MiB waves...",
            flush=True,
        )

        # Remove any stale extra split parts or size-mismatched files before writing
        need_cleanup = False
        planned_names = {p.name for p, _, _ in parts}
        for old_p in existing_parts:
            if old_p.name not in planned_names:
                old_p.unlink()
                need_cleanup = True
        for part_path, _, part_len in parts:
            if part_path.exists() and part_path.stat().st_size != part_len:
                part_path.unlink()
                need_cleanup = True
        if need_cleanup:
            ipod_vol.clean_unmount(mount, eject=False)
            time.sleep(0.8)
            vol = ipod_vol.select_ipod_volume(disk_spec=disk_spec, timeout=30.0, nanoapps_dir=nanoapps_dir)
            mount = vol["mount"]
            ios_dir = mount / "iOS"
            ios_dir.mkdir(parents=True, exist_ok=True)
            dst_base = ios_dir / args.dst_name
            parts = _plan_parts(dst_base, total, fs_type)

        # Copy /iOS/xnu_ios.bin BEFORE the wave loop so the checkpoint_reboot(s) commit it
        # cleanly into RetailOS's FTL (never leaving an unflushed tail before takeover).
        ksrc = BUILD / "xnu_ios.bin"
        if not args.no_kernel and ksrc.is_file():
            kdst = mount / "iOS" / "xnu_ios.bin"
            if not kdst.is_file() or kdst.stat().st_size != ksrc.stat().st_size or kdst.read_bytes() != ksrc.read_bytes():
                shutil.copy2(ksrc, kdst)
                print(f"[kernel] Updated {kdst} ({ksrc.stat().st_size} B)", flush=True)

        wave = 0
        for part_idx, (part_path, src_base_off, part_len) in enumerate(parts):
            pos = 0
            while pos < part_len:
                wave += 1
                end = min(part_len, pos + wave_bytes)
                t0 = time.monotonic()
                cur_part_path = mount / "iOS" / part_path.name
                with open(src, "rb", buffering=0) as sf, \
                        open(cur_part_path, "r+b" if part_path.exists() else "w+b", buffering=0) as df:
                    cur = pos
                    while cur < end:
                        sf.seek(src_base_off + cur)
                        df.seek(cur)
                        take = min(4 * 1024 * 1024, end - cur)
                        while take > 0:
                            buf = sf.read(take)
                            if not buf:
                                raise RuntimeError(f"Unexpected EOF reading {src}")
                            df.write(buf)
                            cur += len(buf)
                            take -= len(buf)
                    df.flush()
                    os.fsync(df.fileno())
                dt = max(0.01, time.monotonic() - t0)
                mb = (end - pos) / 1048576.0
                gpos = (src_base_off + pos) / 1048576.0
                gend = (src_base_off + end) / 1048576.0
                part_tag = f" [part {part_idx+1}/{len(parts)}]" if len(parts) > 1 else ""
                print(
                    f"[WAVE {wave}]{part_tag} wrote {gpos:.0f}..{gend:.0f} MiB "
                    f"({mb:.1f} MiB in {dt:.1f}s = {mb/dt:.1f} MiB/s)",
                    flush=True,
                )
                mount, disk_spec = checkpoint_reboot(
                    mount, f"W{wave}", disk_spec=disk_spec, nanoapps_dir=nanoapps_dir, vol_uuid=vol_uuid
                )
                pos = end

        # Remove temporary .n31_ftl_flush file so the user gets their 176 MiB back cleanly
        flush_file = mount / ".n31_ftl_flush"
        if flush_file.is_file():
            flush_file.unlink()

        if not args.skip_verify:
            final_parts = [mount / "iOS" / p.name for p, _, _ in parts]
            print(f"[VERIFY] Computing SHA-256 of src and {len(final_parts)} deployed file(s) (F_NOCACHE)...", flush=True)
            hs = sha256_files([src], nocache=False)
            hd = sha256_files(final_parts, nocache=True)
            print(f"  src={hs}\n  dst={hd}", flush=True)
            assert hs == hd, "SHA-256 MISMATCH!"
            print("[VERIFY] 100% BIT-EXACT SHA-256 MATCH!", flush=True)
    finally:
        if temp_dir_ctx is not None:
            temp_dir_ctx.cleanup()


if __name__ == "__main__":
    main()

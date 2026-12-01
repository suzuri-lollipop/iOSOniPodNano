#!/usr/bin/env python3
"""Shared iPod nano 7G volume, image naming, sizing, and NanoApps discovery helpers.

Handles both HFS+ and FAT32 formatted iPods, multiple simultaneously connected
iPods (via --disk / IPOD_DEV / IPOD_MOUNT or interactive selection), the
canonical /iOS/iOS <ver>.img layout (plus >4 GiB FAT32 split parts .img.1/.img.2),
and automatic NanoApps dependency discovery/cloning.
"""
from __future__ import annotations

import os
from pathlib import Path
import plistlib
import re
import shutil
import struct
import subprocess
import sys
import time

NANOAPPS_REPO_URL = "https://github.com/nfzerox/NanoApps.git"
FAT32_SPLIT_BYTES = 3584 * 1024 * 1024  # 3.5 GiB (4 KiB aligned, safely < 4 GiB FAT32 limit)
RETAIL_RESERVE_BYTES = 256 * 1024 * 1024  # Always keep >= 256 MiB free for RetailOS FTL GC

IS_WINDOWS = os.name == "nt"

if IS_WINDOWS:
    import ctypes
    from ctypes import wintypes

    _kernel32 = ctypes.windll.kernel32
    _kernel32.CreateFileW.restype = ctypes.c_void_p
    _kernel32.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD,
                                      ctypes.c_void_p, wintypes.DWORD, wintypes.DWORD,
                                      ctypes.c_void_p]
    _kernel32.CloseHandle.restype = wintypes.BOOL
    _kernel32.CloseHandle.argtypes = [ctypes.c_void_p]
    _kernel32.FlushFileBuffers.restype = wintypes.BOOL
    _kernel32.FlushFileBuffers.argtypes = [ctypes.c_void_p]
    _kernel32.DeviceIoControl.restype = wintypes.BOOL
    _kernel32.DeviceIoControl.argtypes = [ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p,
                                          wintypes.DWORD, ctypes.c_void_p, wintypes.DWORD,
                                          ctypes.POINTER(wintypes.DWORD), ctypes.c_void_p]
    _GENERIC_WRITE = 0x40000000
    _FILE_SHARE_ALL = 0x3
    _OPEN_EXISTING = 3
    _DRIVE_REMOVABLE = 2

    def _ctl_code(dev, fn, method=0, acc=0):
        return (dev << 16) | (acc << 14) | (fn << 2) | method

    FSCTL_LOCK_VOLUME = _ctl_code(0x00000009, 6)
    FSCTL_DISMOUNT_VOLUME = _ctl_code(0x00000009, 8)
    IOCTL_STORAGE_LOAD_MEDIA = _ctl_code(0x0000002D, 0x203)
    IOCTL_STORAGE_EJECT_MEDIA = _ctl_code(0x0000002D, 0x202)
    IOCTL_STORAGE_GET_DEVICE_NUMBER = _ctl_code(0x0000002D, 0x120)

    def _win_root(mount) -> str:
        letter = str(mount).rstrip("\\/:")[-1]
        return f"\\\\.\\{letter}:"

    def _win_open(root, access=_GENERIC_WRITE):
        h = _kernel32.CreateFileW(root, access, _FILE_SHARE_ALL, None, _OPEN_EXISTING, 0, None)
        return None if h in (0, -1, None) else h

    def _win_ioctl(h, code) -> bool:
        got = wintypes.DWORD()
        return bool(_kernel32.DeviceIoControl(h, code, None, 0, None, 0,
                                              ctypes.byref(got), None))

    def _win_phys_drive_number(root):
        h = _win_open(root, access=0)
        if h is None:
            return None
        try:
            buf = (wintypes.DWORD * 3)()
            got = wintypes.DWORD()
            ok = _kernel32.DeviceIoControl(h, IOCTL_STORAGE_GET_DEVICE_NUMBER, None, 0,
                                           buf, 12, ctypes.byref(got), None)
            return int(buf[1]) if ok else None
        finally:
            _kernel32.CloseHandle(h)


def normalize_os_ver(ver: str) -> str:
    """Normalize CLI/user OS version string ('435' -> '4.3.5')."""
    v = str(ver).strip()
    if v in ("435", "4.3", "4.3.5"):
        return "4.3.5"
    return v


def xnu_ios_ver_int(ver: str) -> str:
    """Return integer token passed to XNU ios_ver= bootarg ('4.3.5' -> '435')."""
    v = normalize_os_ver(ver)
    return "435" if v == "4.3.5" else v


def ipod_img_name(ver: str) -> str:
    """Canonical human-readable image filename inside /iOS/ on the iPod."""
    return f"iOS {normalize_os_ver(ver)}.img"


def build_img_name(ver: str) -> str:
    """Canonical filename inside local build/ directory."""
    v = normalize_os_ver(ver).replace(".", "_")
    return f"ios_{v}.img" if "." in normalize_os_ver(ver) else f"ios{v}.img"


def legacy_img_names(ver: str) -> list[str]:
    """Legacy filenames checked for backward compatibility when reading existing volumes."""
    v = normalize_os_ver(ver)
    xv = xnu_ios_ver_int(v)
    out = [ipod_img_name(v), f"ios{xv}.img"]
    if v == "4.3.5":
        out.extend(["ios_4_3_5.img", "iOS 4.3.5.img"])
    return list(dict.fromkeys(out))


def image_part_paths(base_path: Path) -> list[Path]:
    """Return [base, base.1, base.2, ...] for all existing contiguous split parts."""
    if not base_path.is_file():
        return []
    parts = [base_path]
    idx = 1
    while idx < 16:
        p = Path(f"{base_path}.{idx}")
        if not p.is_file():
            break
        parts.append(p)
        idx += 1
    return parts


def image_total_bytes(base_path: Path) -> int:
    return sum(p.stat().st_size for p in image_part_paths(base_path))


def resolve_ipod_img(mount: Path, ver: str) -> Path | None:
    """Locate an installed iOS image on the iPod (prefers /iOS/iOS <ver>.img, falls back to legacy)."""
    ios_dir = mount / "iOS"
    for name in legacy_img_names(ver):
        p = ios_dir / name
        if p.is_file():
            return p
    for name in legacy_img_names(ver):
        p = mount / name
        if p.is_file():
            return p
    return None


def list_installed_images(mount: Path) -> list[Path]:
    """Return sorted list of installed base .img files on an iPod volume (/iOS/ first, then root)."""
    seen: set[str] = set()
    found: list[Path] = []
    for d in (mount / "iOS", mount):
        if not d.is_dir():
            continue
        for p in sorted(d.iterdir(), key=lambda x: x.name.lower()):
            if not p.is_file():
                continue
            nl = p.name.lower()
            if not nl.endswith(".img"):
                continue
            if nl.startswith("._"):
                continue
            if not (nl.startswith("ios")):
                continue
            key = nl
            if key not in seen:
                seen.add(key)
                found.append(p)
    return found


def find_nanoapps_dir(repo_root: Path, auto_clone: bool = False) -> Path:
    """Locate NanoApps checkout (NANOAPPS_DIR, ../NanoApps, or third_party/NanoApps).
    Optionally clones https://github.com/nfzerox/NanoApps.git into third_party/NanoApps."""
    candidates = []
    env_dir = os.environ.get("NANOAPPS_DIR")
    if env_dir:
        candidates.append(Path(env_dir).expanduser())
    candidates.append(repo_root.parent / "NanoApps")
    candidates.append(repo_root / "third_party/NanoApps")
    for c in candidates:
        if (c / "sdk/hb_app.mk").is_file():
            return c.resolve()
    dst = repo_root / "third_party/NanoApps"
    if auto_clone:
        print(f"==> Cloning NanoApps dependency into {dst} ...", flush=True)
        dst.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["git", "clone", "--depth", "1", NANOAPPS_REPO_URL, str(dst)], check=True)
        if (dst / "sdk/hb_app.mk").is_file():
            return dst.resolve()
    return candidates[-1]


def _diskutil_info(target: str) -> dict:
    try:
        raw = subprocess.check_output(["diskutil", "info", "-plist", target], stderr=subprocess.DEVNULL)
        return plistlib.loads(raw)
    except Exception:
        return {}


def _detect_fs_type(info: dict) -> str:
    fs = str(info.get("FilesystemType") or info.get("FilesystemName") or "").lower()
    if "msdos" in fs or "fat" in fs:
        return "FAT32"
    if "hfs" in fs:
        return "HFS+"
    return fs.upper() or "UNKNOWN"


def _is_ipod_mount(mount: Path) -> bool:
    if not mount.is_dir():
        return False
    return (
        (mount / "iPod_Control").is_dir()
        or (mount / ".VolumeIcon.icns").is_file()
        or (mount / "Apps").is_dir()
    )


def find_ipod_volumes() -> list[dict]:
    """Return metadata dicts for all currently mounted iPod nano volumes."""
    if IS_WINDOWS:
        return _find_ipod_volumes_windows()
    vols: list[dict] = []
    volumes_dir = Path("/Volumes")
    if not volumes_dir.is_dir():
        return vols
    for entry in sorted(volumes_dir.iterdir(), key=lambda p: p.name):
        if entry.is_symlink() or not entry.is_dir():
            continue
        if not _is_ipod_mount(entry):
            continue
        info = _diskutil_info(str(entry))
        dev = str(info.get("DeviceNode") or "")
        whole = str(info.get("ParentWholeDisk") or "")
        if not dev:
            continue
        # Confirm it's an Apple iPod external disk (never touch internal macOS volumes)
        if info.get("Internal", False):
            continue
        fs_type = _detect_fs_type(info)
        st = shutil.disk_usage(entry)
        vols.append({
            "mount": entry,
            "dev": dev,
            "whole_disk": f"/dev/{whole}" if whole else dev,
            "fs_type": fs_type,
            "free_bytes": st.free,
            "total_bytes": st.total,
            "name": entry.name,
            "uuid": str(info.get("VolumeUUID") or ""),
            "part_offset_bytes": int(info.get("PartitionOffset") or 0),
            "images": list_installed_images(entry),
        })
    return vols


def _find_ipod_volumes_windows() -> list[dict]:
    """Windows: removable FAT32 drives that look like an iPod nano volume."""
    vols: list[dict] = []
    mask = _kernel32.GetLogicalDrives()
    for i in range(26):
        if not (mask >> i) & 1:
            continue
        letter = chr(ord("A") + i)
        root = f"{letter}:\\"
        if _kernel32.GetDriveTypeW(root) != _DRIVE_REMOVABLE:
            continue
        label = ctypes.create_unicode_buffer(261)
        fsname = ctypes.create_unicode_buffer(261)
        serial = wintypes.DWORD()
        maxcomp = wintypes.DWORD()
        flags = wintypes.DWORD()
        if not _kernel32.GetVolumeInformationW(root, label, 261, ctypes.byref(serial),
                                               ctypes.byref(maxcomp), ctypes.byref(flags),
                                               fsname, 261):
            continue
        if (fsname.value or "").upper() not in ("FAT", "FAT32"):
            continue
        mount = Path(f"{letter}:")
        if not _is_ipod_mount(mount):
            continue
        st = shutil.disk_usage(mount)
        num = _win_phys_drive_number(root)
        vols.append({
            "mount": mount,
            "dev": root,
            "whole_disk": f"\\\\.\\PhysicalDrive{num}" if num is not None else root,
            "fs_type": "FAT32",
            "free_bytes": st.free,
            "total_bytes": st.total,
            "name": label.value or letter,
            "uuid": f"{serial.value & 0xFFFFFFFF:08X}",
            "part_offset_bytes": 0,
            "images": list_installed_images(mount),
        })
    return vols


def _match_volume(vols: list[dict], spec: str) -> dict | None:
    s = spec.strip()
    if not s:
        return None
    for v in vols:
        if s in (str(v["mount"]), v["name"], v["dev"], v["whole_disk"], v.get("uuid", ""),
                 os.path.basename(v["dev"]), os.path.basename(v["whole_disk"])):
            return v
        if IS_WINDOWS:
            s2 = s.rstrip("\\/").upper().rstrip(":") + ":"
            if s2 == str(v["mount"]).upper():
                return v
        # Also match e.g. /dev/disk45 against /dev/disk45s2
        if s.startswith("/dev/") and v["dev"].startswith(s):
            return v
        if not s.startswith("/") and os.path.basename(v["dev"]).startswith(s):
            return v
    return None


def try_mount_ipod(disk_spec: str | None = None, nanoapps_dir: Path | None = None) -> None:
    """Attempt to mount an unmounted/ejected iPod nano volume cleanly."""
    if IS_WINDOWS:
        # Windows auto-mounts on media insertion; try a storage LOAD_MEDIA on the
        # physical drive backing the requested letter (re-loads ejected media).
        root = _win_root(disk_spec) if disk_spec and len(disk_spec.rstrip("\\/:")) == 1 else None
        if root:
            h = _win_open(root, access=0)
            if h is not None:
                _win_ioctl(h, IOCTL_STORAGE_LOAD_MEDIA)
                _kernel32.CloseHandle(h)
        return
    if disk_spec:
        if disk_spec.startswith("/dev/"):
            subprocess.run(["diskutil", "mountDisk", disk_spec], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        else:
            subprocess.run(["diskutil", "mount", disk_spec], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    else:
        subprocess.run(["diskutil", "mount", "iPod"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if find_ipod_volumes():
        return
    # If ejected onto RetailOS Home Screen, reload USB media via NanoApps' MacDevice
    if nanoapps_dir and (nanoapps_dir / "tools/macos/ipod_sg_raw").is_file():
        sys.path.insert(0, str(nanoapps_dir / "tools"))
        try:
            from macos_transport import MacDevice
            MacDevice(nanoapps_dir).mount()
        except Exception:
            pass


def select_ipod_volume(
    disk_spec: str | None = None,
    prefer_with_ios: bool = False,
    timeout: float = 25.0,
    nanoapps_dir: Path | None = None,
    interactive: bool = False,
) -> dict:
    """Resolve and return the target iPod volume dict. Supports HFS+ & FAT32 and multiple iPods."""
    spec = disk_spec or os.environ.get("IPOD_MOUNT") or os.environ.get("IPOD_DEV")
    t0 = time.monotonic()
    while True:
        vols = find_ipod_volumes()
        if spec:
            m = _match_volume(vols, spec)
            if m is not None:
                return m
        elif vols:
            if len(vols) == 1:
                return vols[0]
            if interactive and sys.stdin.isatty():
                print("\nMultiple iPod nano volumes detected:")
                for idx, v in enumerate(vols, 1):
                    free_gb = v["free_bytes"] / (1024 ** 3)
                    tot_gb = v["total_bytes"] / (1024 ** 3)
                    print(f"  {idx}) {v['mount']}  ({v['dev']}, {v['fs_type']}, "
                          f"{free_gb:.1f}/{tot_gb:.1f} GiB free, {len(v['images'])} iOS image(s))")
                raw = input("Select iPod [1]: ").strip() or "1"
                try:
                    pick = int(raw) - 1
                    if 0 <= pick < len(vols):
                        return vols[pick]
                except ValueError:
                    pass
                return vols[0]
            if prefer_with_ios:
                with_ios = [v for v in vols if v["images"]]
                if with_ios:
                    chosen = with_ios[0]
                    print(f"[ipod] Multiple iPods mounted; selected {chosen['mount']} ({chosen['dev']}, "
                          f"{len(chosen['images'])} iOS image(s)). Set IPOD_DEV to override.", flush=True)
                    return chosen
            chosen = vols[0]
            print(f"[ipod] Multiple iPods mounted; selected {chosen['mount']} ({chosen['dev']}). "
                  "Set IPOD_DEV or --disk to override.", flush=True)
            return chosen

        if time.monotonic() - t0 >= timeout:
            hint = f" matching '{spec}'" if spec else ""
            raise RuntimeError(f"Timed out waiting for mounted iPod volume{hint}")
        try_mount_ipod(spec, nanoapps_dir=nanoapps_dir)
        time.sleep(0.8)


def clean_unmount(mount: Path, eject: bool = False) -> None:
    """Cleanly sync and unmount/eject an iPod volume (NEVER uses force!)."""
    if IS_WINDOWS:
        return _clean_unmount_windows(mount, eject)
    subprocess.run(["sync"], check=False)
    verb = "eject" if eject else "unmount"
    for i in range(10):
        r = subprocess.run(["diskutil", verb, str(mount)], text=True, capture_output=True)
        if r.returncode == 0 or "not currently mounted" in (r.stderr + r.stdout).lower():
            return
        print(f"  {verb} retry {i+1}: {r.stderr.strip()}", flush=True)
        time.sleep(1.2)
    raise RuntimeError(f"Failed to cleanly {verb} {mount}")


def _clean_unmount_windows(mount: Path, eject: bool) -> None:
    """Flush + lock + dismount the volume (never force); optional media eject."""
    root = _win_root(mount)
    last_err = "handle unavailable"
    for attempt in range(10):
        h = _win_open(root)
        if h is None:
            if eject:
                return  # volume already gone
            time.sleep(1.0)
            continue
        try:
            _kernel32.FlushFileBuffers(h)
            locked = _win_ioctl(h, FSCTL_LOCK_VOLUME)
            dismounted = False
            if locked:
                dismounted = _win_ioctl(h, FSCTL_DISMOUNT_VOLUME)
            if eject:
                _win_ioctl(h, IOCTL_STORAGE_EJECT_MEDIA)
                return
            if locked and dismounted:
                return
            last_err = "volume busy (open files elsewhere); flush only"
        finally:
            _kernel32.CloseHandle(h)
        print(f"  unmount retry {attempt + 1}: {last_err}", flush=True)
        time.sleep(1.2)
    raise RuntimeError(f"Failed to cleanly unmount {mount}: {last_err}")


def parse_size_mb(text: str) -> int:
    """Parse a human size string ('4G', '4.5G', '2048M', '6144') into MiB."""
    s = text.strip().upper().replace(" ", "")
    m = re.fullmatch(r"(\d+(?:\.\d+)?)(GB|GIB|G|MB|MIB|M)?", s)
    if not m:
        raise ValueError(f"Invalid size '{text}' (examples: 2G, 4.5G, 6G, 2048M)")
    val = float(m.group(1))
    unit = m.group(2) or "M"
    if unit.startswith("G"):
        mb = int(round(val * 1024.0))
    else:
        mb = int(round(val))
    if mb < 256:
        raise ValueError(f"Size {mb} MiB is too small for an iOS rootfs")
    return mb


def resize_rootfs_copy(src: Path, target_mb: int, dst: Path) -> Path:
    """Create a cleanly resized HFSX copy of src at dst with exact target_mb MiB size."""
    src_mb = (src.stat().st_size + 1048575) // 1048576
    if target_mb <= src_mb:
        print(f"[size] Requested {target_mb} MiB <= built image size {src_mb} MiB; using built image as-is.", flush=True)
        return src
    if IS_WINDOWS:
        print(f"[size] Windows: on-the-fly HFSX growth unsupported; using built image "
              f"({src_mb} MiB) as-is. Rebuild with --size-mb {target_mb} to grow.", flush=True)
        return src
    print(f"[size] Expanding {src.name} ({src_mb} MiB -> {target_mb} MiB) into {dst.name} ...", flush=True)
    if dst.exists():
        dst.unlink()
    shutil.copy2(src, dst)
    subprocess.run([
        "hdiutil", "resize",
        "-imagekey", "diskimage-class=CRawDiskImage",
        "-size", f"{target_mb}m",
        str(dst),
    ], check=True)
    # Verify HFS+ volume header grew cleanly
    with open(dst, "rb") as f:
        f.seek(1024)
        vh = f.read(64)
    if len(vh) >= 48 and vh[:2] in (b"H+", b"HX"):
        blk_sz, total_blks = struct.unpack(">II", vh[40:48])
        hfs_bytes = blk_sz * total_blks
        print(f"[size] HFSX volume resized cleanly: {hfs_bytes / 1048576:.1f} MiB "
              f"({total_blks} x {blk_sz} B blocks)", flush=True)
    return dst

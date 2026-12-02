#!/usr/bin/env python3
"""Build FAT32 max single-file iOS 1-10 rootfs images (zipped per OS) + standalone XNU kernel.

For every supported iOS release (1, 2, 3, 4, 4.3.5, 5, 6, 7, 8, 9, 10):
  1. Builds the unified N31 XNU kernel bundle (`xnu_ios.bin`) once as a standalone file.
  2. Extracts `build/MBXGLEngine` from iOS 4.2.1 if any iOS 4.3.5-10 release is requested.
  3. Builds each release's HFSX rootfs image at the maximum single-file size allowed on a
     FAT32 volume (`4095 MiB` = 4,293,918,720 bytes, 1 MiB / 4 KiB aligned and strictly
     below the 2^32 - 1 = 4,294,967,295-byte FAT32 file size ceiling).
  4. Packages ONLY the OS image (`iOS <ver>.img`) into a ZIP64 deflate archive
     `<out-dir>/iOS_<ver>.zip` (leaving `xnu_ios.bin` as a separate standalone file so
     kernel updates do not require re-uploading all OS archives), and records SHA-256
     checksums in `SHA256SUMS.txt`.

Usage:
  python3 n31/tools/build_release_zips.py
  python3 n31/tools/build_release_zips.py --os 3 6 --out-dir build/release_zips
  python3 n31/tools/build_release_zips.py --remove-img   # reclaim 4 GiB raw .img after each zip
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
import time
import zipfile

N31_TOOLS = Path(__file__).resolve().parent
N31 = N31_TOOLS.parent
REPO = N31.parent
BUILD = REPO / "build"

sys.path.insert(0, str(N31_TOOLS))
import ipod_vol  # noqa: E402
from ipsw_fetch import ensure_mbxglengine_from_ios421  # noqa: E402

# FAT32 single-file hard limit is 2^32 - 1 = 4,294,967,295 bytes.
# 4095 MiB (4,293,918,720 bytes = 0xFFF00000) is the maximum whole-MiB,
# 4 KiB / 64 KiB / 1 MiB-aligned single image size that fits on FAT32 without splitting.
FAT32_MAX_BYTES = (1 << 32) - 1
FAT32_MAX_SINGLE_IMG_MB = 4095

# Ordered list of all supported releases: (ver, label, builder_script, needs_mbxglengine)
RELEASE_SPECS: list[tuple[str, str, str, bool]] = [
    ("1",     "iOS 1.1.5",  "build_ios1_rootfs.py",      False),
    ("2",     "iOS 2.2.1",  "build_ios2_rootfs.py",      False),
    ("3",     "iOS 3.1.3",  "build_ios3_rootfs.py",      False),
    ("4",     "iOS 4.2.1",  "build_ios4_rootfs.py",      False),
    ("4.3.5", "iOS 4.3.5",  "build_ios_4_3_5_rootfs.py", True),
    ("5",     "iOS 5.1.1",  "build_ios5_rootfs.py",      True),
    ("6",     "iOS 6.1.6",  "build_ios6_rootfs.py",      True),
    ("7",     "iOS 7.1.2",  "build_ios7_rootfs.py",      True),
    ("8",     "iOS 8.4.1",  "build_ios8_rootfs.py",      True),
    ("9",     "iOS 9.3.5",  "build_ios9_rootfs.py",      True),
    ("10",    "iOS 10.3.4", "build_ios10_rootfs.py",     True),
]
SPEC_BY_VER = {row[0]: row for row in RELEASE_SPECS}


def _env_with_brew() -> dict[str, str]:
    env = os.environ.copy()
    for prefix in ("/opt/homebrew", "/usr/local"):
        bdir = f"{prefix}/bin"
        if os.path.isdir(bdir) and bdir not in env.get("PATH", "").split(os.pathsep):
            env["PATH"] = bdir + os.pathsep + env.get("PATH", "")
        ldir = f"{prefix}/lib"
        if os.path.isdir(ldir):
            prev = env.get("DYLD_FALLBACK_LIBRARY_PATH", "")
            if ldir not in prev.split(os.pathsep):
                env["DYLD_FALLBACK_LIBRARY_PATH"] = f"{ldir}:{prev}" if prev else ldir
    return env


def _run(cmd: list[str], env: dict[str, str] | None = None) -> None:
    print("  $", " ".join(str(x) for x in cmd), flush=True)
    subprocess.run([str(x) for x in cmd], env=env, check=True)


def _sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            chunk = f.read(4 * 1024 * 1024)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def _parse_releases(raw_args: list[str] | None) -> list[str]:
    if not raw_args:
        return [row[0] for row in RELEASE_SPECS]
    tokens: list[str] = []
    for item in raw_args:
        for part in item.split(","):
            part = part.strip()
            if part:
                tokens.append(part)
    if any(t.lower() == "all" for t in tokens):
        return [row[0] for row in RELEASE_SPECS]
    selected: list[str] = []
    for t in tokens:
        v = ipod_vol.normalize_os_ver(t)
        if v not in SPEC_BY_VER:
            valid = ", ".join(row[0] for row in RELEASE_SPECS)
            sys.exit(f"ERROR: Unsupported iOS release '{t}'. Supported: {valid}")
        if v not in selected:
            selected.append(v)
    return selected


def _verify_hfs_image(img_path: Path, expected_mb: int, allow_over_fat32: bool) -> None:
    if not img_path.is_file():
        raise RuntimeError(f"Missing generated image: {img_path}")
    size = img_path.stat().st_size
    expected_bytes = expected_mb * 1024 * 1024
    if size != expected_bytes:
        raise RuntimeError(
            f"Image size mismatch for {img_path.name}: got {size} bytes, expected {expected_bytes} ({expected_mb} MiB)"
        )
    if size % 4096 != 0:
        raise RuntimeError(f"Image {img_path.name} ({size} bytes) is not 4 KiB aligned")
    if not allow_over_fat32 and size > FAT32_MAX_BYTES:
        raise RuntimeError(
            f"Image {img_path.name} ({size} bytes) exceeds FAT32 single-file limit ({FAT32_MAX_BYTES} bytes)"
        )
    with open(img_path, "rb") as f:
        f.seek(1024)
        vh = f.read(48)
    if len(vh) < 48 or vh[:2] not in (b"H+", b"HX"):
        raise RuntimeError(f"Invalid HFS+/HFSX volume header signature in {img_path.name}: {vh[:2]!r}")
    blk_sz, total_blks = struct.unpack(">II", vh[40:48])
    print(
        f"  [verify] {img_path.name}: {size:,} B ({size // 1048576} MiB), "
        f"sig={vh[:2].decode()}, {total_blks} x {blk_sz} B blocks (FAT32 single-file OK)",
        flush=True,
    )


def _zip_img_only(
    img_path: Path,
    zip_path: Path,
    prefix_dir: str = "",
    compress_level: int = 6,
) -> None:
    zip_path.parent.mkdir(parents=True, exist_ok=True)
    tmp_zip = zip_path.with_suffix(zip_path.suffix + ".tmp")
    if tmp_zip.exists():
        tmp_zip.unlink()

    prefix = prefix_dir.strip("/")
    img_arc = f"{prefix}/{img_path.name}" if prefix else img_path.name

    t0 = time.monotonic()
    print(
        f"  [zip] Packaging {img_arc} -> {zip_path.name} (ZIP64, deflate level {compress_level})...",
        flush=True,
    )
    with zipfile.ZipFile(
        tmp_zip,
        mode="w",
        compression=zipfile.ZIP_DEFLATED,
        compresslevel=compress_level,
        allowZip64=True,
    ) as zf:
        zf.write(img_path, arcname=img_arc)

    # Verify archive structure and entry size match source image
    with zipfile.ZipFile(tmp_zip, mode="r") as zf:
        infos = {zi.filename: zi for zi in zf.infolist()}
        if list(infos.keys()) != [img_arc]:
            raise RuntimeError(f"Zip {tmp_zip} unexpected entries: {list(infos)}")
        if infos[img_arc].file_size != img_path.stat().st_size:
            raise RuntimeError(f"Zip entry size mismatch for {img_arc}")

    os.replace(tmp_zip, zip_path)
    dt = time.monotonic() - t0
    raw_mb = img_path.stat().st_size / 1048576.0
    zip_mb = zip_path.stat().st_size / 1048576.0
    ratio = (100.0 * zip_mb / raw_mb) if raw_mb > 0 else 0.0
    print(
        f"  [zip] Done in {dt:.1f}s: {zip_path} ({zip_mb:.1f} MiB, {ratio:.1f}% of {raw_mb:.1f} MiB raw)",
        flush=True,
    )


def _zip_filename(ver: str) -> str:
    tag = ipod_vol.normalize_os_ver(ver).replace(".", "_")
    return f"iOS_{tag}.zip"


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument(
        "--os",
        nargs="+",
        default=None,
        help="Subset of iOS releases to build (e.g. --os 3 6 or --os 1,2,3; default: all 11 releases)",
    )
    ap.add_argument(
        "--size-mb",
        type=int,
        default=FAT32_MAX_SINGLE_IMG_MB,
        help=f"RootFS image size in MiB (default: {FAT32_MAX_SINGLE_IMG_MB} = max whole-MiB single file on FAT32)",
    )
    ap.add_argument(
        "--allow-over-fat32",
        action="store_true",
        help="Allow --size-mb > 4095 (exceeds FAT32 single-file limit; requires HFS+ or split deploy)",
    )
    ap.add_argument(
        "--out-dir",
        type=Path,
        default=BUILD / "release_zips",
        help="Output directory for release zips, kernel copy, and SHA256SUMS.txt (default: build/release_zips)",
    )
    ap.add_argument(
        "--img-dir",
        type=Path,
        default=None,
        help="Directory for uncompressed .img files (default: <out-dir>/imgs)",
    )
    ap.add_argument(
        "--prefix-dir",
        default="",
        help="Optional folder prefix inside each zip (default: '' -> flat 'iOS <ver>.img'; kernel is separate)",
    )
    ap.add_argument(
        "--compress-level",
        type=int,
        default=6,
        choices=range(0, 10),
        help="Deflate compression level 0-9 (default: 6)",
    )
    ap.add_argument(
        "--remove-img",
        action="store_true",
        help="Delete each raw .img file immediately after its zip is verified to save disk space",
    )
    ap.add_argument(
        "--skip-kernel-build",
        action="store_true",
        help="Reuse existing build/xnu_ios.bin and build tools without running make",
    )
    ap.add_argument(
        "--force",
        action="store_true",
        help="Rebuild images and zips even if the target zip already exists",
    )
    ap.add_argument(
        "--patchram",
        type=Path,
        default=None,
        help="Optional Broadcom BCM2076B1 PatchRAM .hcd firmware path passed to builders that accept --patchram",
    )
    args = ap.parse_args()

    if args.size_mb < 350:
        sys.exit(f"ERROR: --size-mb {args.size_mb} is too small for an iOS rootfs")
    if not args.allow_over_fat32 and args.size_mb > FAT32_MAX_SINGLE_IMG_MB:
        sys.exit(
            f"ERROR: --size-mb {args.size_mb} exceeds FAT32 max single-file size "
            f"({FAT32_MAX_SINGLE_IMG_MB} MiB = {FAT32_MAX_SINGLE_IMG_MB * 1048576:,} bytes). "
            "Pass --allow-over-fat32 to override."
        )

    releases = _parse_releases(args.os)
    out_dir = args.out_dir.resolve()
    img_dir = (args.img_dir or (out_dir / "imgs")).resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    img_dir.mkdir(parents=True, exist_ok=True)

    env = _env_with_brew()
    kernel_bundle = BUILD / "xnu_ios.bin"

    print(
        f"=== N31 Release Image + Kernel Zip Builder ===\n"
        f"  Releases:   {', '.join(releases)} ({len(releases)} total)\n"
        f"  Image size: {args.size_mb} MiB ({args.size_mb * 1048576:,} bytes"
        f"{', FAT32 max single file' if args.size_mb == FAT32_MAX_SINGLE_IMG_MB else ''})\n"
        f"  Output dir: {out_dir}\n"
        f"  Image dir:  {img_dir}{' (removed after zip)' if args.remove_img else ''}\n",
        flush=True,
    )

    # 1. Build XNU kernel bundle + N31 userspace tools once
    if args.skip_kernel_build and kernel_bundle.is_file():
        print(f"[kernel] Reusing existing {kernel_bundle} ({kernel_bundle.stat().st_size:,} bytes)", flush=True)
    else:
        print("[kernel] Building N31 XNU kernel, userspace tools, and xnu_ios.bin bundle...", flush=True)
        _run(["make", "-C", str(N31), "kernel", "tools", "bundle"], env=env)
    if not kernel_bundle.is_file():
        sys.exit(f"ERROR: Kernel bundle not found at {kernel_bundle}")

    # Copy kernel image alongside the zips
    out_kernel = out_dir / "xnu_ios.bin"
    shutil.copyfile(kernel_bundle, out_kernel)

    # 2. Ensure MBXGLEngine is extracted once if any iOS 4.3.5-10 release is requested
    if any(SPEC_BY_VER[v][3] for v in releases):
        ensure_mbxglengine_from_ios421(REPO, BUILD)

    # Auto-detect PatchRAM if not explicitly passed
    patchram = args.patchram
    if patchram is None:
        for cand in (N31 / "firmware/bcm2076b1_patchram.hcd", BUILD / "firmware/bcm2076b1_patchram.hcd"):
            if cand.is_file():
                patchram = cand
                break

    # 3. Build each requested release at target size and zip together with xnu_ios.bin
    results: list[tuple[str, str, Path, int, float]] = []
    t_all = time.monotonic()

    for idx, ver in enumerate(releases, 1):
        _, label, script_name, _ = SPEC_BY_VER[ver]
        img_name = ipod_vol.ipod_img_name(ver)
        img_path = img_dir / img_name
        zip_path = out_dir / _zip_filename(ver)

        print(f"\n[{idx}/{len(releases)}] === {label} ({img_name}, {args.size_mb} MiB) ===", flush=True)
        if zip_path.is_file() and not args.force:
            print(f"  [skip] {zip_path} already exists (pass --force to rebuild)", flush=True)
            results.append((ver, label, zip_path, args.size_mb * 1048576, 0.0))
            continue

        t0 = time.monotonic()
        builder = N31_TOOLS / script_name
        cmd = [
            sys.executable,
            str(builder),
            "--out", str(img_path),
            "--size-mb", str(args.size_mb),
        ]
        # Pass --patchram to builders that support it (iOS 5-10)
        if patchram and ver in ("5", "6", "7", "8", "9", "10"):
            cmd.extend(["--patchram", str(patchram)])
        _run(cmd, env=env)

        _verify_hfs_image(img_path, args.size_mb, args.allow_over_fat32)
        _zip_img_only(
            img_path=img_path,
            zip_path=zip_path,
            prefix_dir=args.prefix_dir,
            compress_level=args.compress_level,
        )

        if args.remove_img and img_path.exists():
            img_path.unlink()
            print(f"  [clean] Removed raw {img_path.name} (saved {args.size_mb} MiB)", flush=True)

        results.append((ver, label, zip_path, args.size_mb * 1048576, time.monotonic() - t0))

    # 4. Write SHA256SUMS.txt
    sums_lines: list[str] = []
    sums_lines.append(f"{_sha256_file(out_kernel)}  {out_kernel.name}")
    for _, _, zp, _, _ in results:
        if zp.is_file():
            sums_lines.append(f"{_sha256_file(zp)}  {zp.name}")
    sums_path = out_dir / "SHA256SUMS.txt"
    sums_path.write_text("\n".join(sums_lines) + "\n")

    print("\n=== Release Zip Build Summary ===", flush=True)
    print(f"Kernel:    {out_kernel} ({out_kernel.stat().st_size / 1048576:.2f} MiB)")
    print(f"Checksums: {sums_path}")
    for ver, label, zp, raw_bytes, elapsed in results:
        zmb = zp.stat().st_size / 1048576.0 if zp.is_file() else 0.0
        rmb = raw_bytes / 1048576.0
        print(f"  - {label:10s} -> {zp.name:18s} ({zmb:6.1f} MiB zip / {rmb:.0f} MiB raw, {elapsed:.1f}s)")
    print(f"Total elapsed: {time.monotonic() - t_all:.1f}s", flush=True)


if __name__ == "__main__":
    main()

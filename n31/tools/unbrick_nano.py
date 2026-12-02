#!/usr/bin/env python3
"""DFU NAND recovery tool for iPod nano 7th generation.

Rolls back post-checkpoint bands via U-Boot DFU to recover a stuck device
without wiping user data.
  (default)          Scan and erase post-checkpoint bands after 'ERASE' confirmation.
  --dry-run          Read-only scan only (ENABLE_ERASE=0).
  --analyze-report   Analyze a saved scan_report.bin offline.
"""

from __future__ import annotations

import argparse
import atexit
import datetime
import json
import os
import platform
import shutil
import signal
import struct
import subprocess
import sys
import time
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parent
N31_DIR = TOOLS_DIR.parent
REPO_ROOT = N31_DIR.parent
BUILD_DIR = REPO_ROOT / "build"
REC_SRC_DIR = N31_DIR / "recovery"
REC_OUT_DIR = BUILD_DIR / "recovery"
UBOOT_BIN = BUILD_DIR / "uboot" / "u-boot.bin"
WIND3X_DIR = BUILD_DIR / "wInd3x"
WIND3X_BIN = WIND3X_DIR / "wInd3x"

sys.path.insert(0, str(TOOLS_DIR))
import nano_dfu as dfu  # noqa: E402

PID_DFU = 0x1234
PID_UBOOT = 0xFF00

N31R_MAGIC = 0x5231334E  # "N31R"
N31R_MAX_BLOCKS = 4096
N31R_MAX_TARGETS = 32
N31R_HDR_FMT = "<10I4B16I32I32I"
N31R_HDR_SIZE = struct.calcsize(N31R_HDR_FMT)
N31R_BLK_FMT = "<8I4B"
N31R_BLK_SIZE = struct.calcsize(N31R_BLK_FMT)

META_TYPE_DATA = 0x01
META_TYPE_INDEX = 0x1C
META_TYPE_CKPT = 0x1F

N31R_BLK_IOS_BANKS = 1 << 0
N31R_BLK_ANY_CKPT = 1 << 1
N31R_BLK_OVERSZ_IDX = 1 << 2

MACOS_AGENTS = ["AMPDevicesAgent", "MobileDeviceUpdater"]
_agents_paused = False


def pause_macos_agents() -> None:
    global _agents_paused
    if platform.system() != "Darwin" or _agents_paused:
        return
    subprocess.run(["killall", "-STOP", *MACOS_AGENTS], capture_output=True)
    _agents_paused = True
    print("[host] Paused macOS AMPDevicesAgent / MobileDeviceUpdater for DFU stability.")


def resume_macos_agents() -> None:
    global _agents_paused
    if not _agents_paused:
        return
    subprocess.run(["killall", "-CONT", *MACOS_AGENTS], capture_output=True)
    _agents_paused = False
    print("[host] Resumed macOS AMPDevicesAgent / MobileDeviceUpdater.")


def _usb_pids() -> set[int]:
    if platform.system() == "Darwin":
        out = subprocess.run(
            ["ioreg", "-p", "IOUSB", "-l", "-w0"],
            capture_output=True, text=True, check=False,
        ).stdout
        pids: set[int] = set()
        vid = pid = None
        for line in out.splitlines():
            if '"idVendor" =' in line:
                vid = int(line.split("=")[1])
            elif '"idProduct" =' in line:
                pid = int(line.split("=")[1])
            if vid is not None and pid is not None:
                if vid == 0x05AC:
                    pids.add(pid)
                vid = pid = None
        return pids
    import usb.core
    return {d.idProduct for d in usb.core.find(find_all=True, idVendor=0x05AC)}


def _wait_for(pred, timeout: float, step: float = 0.25) -> bool:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if pred():
            return True
        time.sleep(step)
    return False


def ensure_wind3x() -> Path:
    if WIND3X_BIN.is_file():
        return WIND3X_BIN
    go_bin = shutil.which("go")
    if not go_bin:
        raise RuntimeError("Go compiler ('go') not found. Install via: brew install go")
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    if not (WIND3X_DIR / "go.mod").is_file():
        print(f"[build] Cloning freemyipod/wInd3x into {WIND3X_DIR}...")
        subprocess.run(
            ["git", "clone", "--depth", "1", "https://github.com/freemyipod/wInd3x.git", str(WIND3X_DIR)],
            check=True,
        )
    # Apply 500 ms macOS USB control timeout patch if not already present
    exp_go = WIND3X_DIR / "pkg" / "exploit" / "exploit.go"
    if exp_go.is_file():
        src = exp_go.read_text()
        if "SetControlTimeout" not in src and "usb.OpenDeviceWithVIDPID" in src:
            src = src.replace(
                '"fmt"\n',
                '"fmt"\n\t"time"\n',
                1,
            ) if '"time"' not in src else src
            src = src.replace(
                "return dev, nil",
                "dev.SetControlTimeout(500 * time.Millisecond)\n\treturn dev, nil",
                1,
            )
            exp_go.write_text(src)
    print(f"[build] Compiling wInd3x -> {WIND3X_BIN}...")
    subprocess.run([go_bin, "build", "-o", str(WIND3X_BIN), "./cmd/wInd3x"], cwd=str(WIND3X_DIR), check=True)
    return WIND3X_BIN


def ensure_uboot() -> Path:
    if UBOOT_BIN.is_file():
        return UBOOT_BIN
    print("[build] Building FreeMyiPod U-Boot...")
    subprocess.run([sys.executable, str(N31_DIR / "uboot" / "build_uboot.py")], check=True)
    if not UBOOT_BIN.is_file():
        raise RuntimeError(f"Expected U-Boot binary at {UBOOT_BIN}")
    return UBOOT_BIN


def build_payload(enable_erase: bool, targets: list[dict] | None = None) -> Path:
    gcc = shutil.which("arm-none-eabi-gcc")
    objcopy = shutil.which("arm-none-eabi-objcopy")
    if not gcc or not objcopy:
        raise RuntimeError("arm-none-eabi-gcc not found. Install via: brew install arm-none-eabi-gcc")
    REC_OUT_DIR.mkdir(parents=True, exist_ok=True)
    tag = "erase" if enable_erase else "scan"
    elf = REC_OUT_DIR / f"n31_recovery_{tag}.elf"
    out_bin = REC_OUT_DIR / f"n31_recovery_{tag}.bin"

    cflags = [
        "-mcpu=cortex-a5", "-marm", "-Os", "-ffreestanding", "-nostdlib",
        "-fno-builtin", "-fno-stack-protector", "-Wall", "-Wextra",
        f"-DENABLE_ERASE={1 if enable_erase else 0}",
    ]
    if enable_erase:
        if not targets:
            raise ValueError("Refusing to compile erase payload with empty target list")
        hdr_path = REC_OUT_DIR / "targets.h"
        lines = [
            "struct n31r_target_spec { uint32_t band; uint32_t exp_m0; uint32_t exp_m1; };",
            f"#define N31R_TARGET_COUNT {len(targets)}u",
            "static const struct n31r_target_spec k_n31r_targets[] = {",
        ]
        for t in targets:
            lines.append(f"    {{ {t['band']}u, 0x{t['m0']:08x}u, 0x{t['m1']:08x}u }},")
        lines.append("};")
        hdr_path.write_text("\n".join(lines) + "\n")
        cflags.append(f'-DN31R_TARGETS_HDR="{hdr_path}"')

    cmd = [
        gcc, *cflags,
        "-T", str(REC_SRC_DIR / "recovery.ld"),
        "-Wl,--gc-sections", "-Wl,--no-warn-rwx-segments",
        str(REC_SRC_DIR / "start.S"),
        str(REC_SRC_DIR / "n31_recovery.c"),
        "-lgcc",
        "-o", str(elf),
    ]
    subprocess.run(cmd, check=True)
    subprocess.run([objcopy, "-O", "binary", str(elf), str(out_bin)], check=True)
    return out_bin


def parse_n31r_report(raw: bytes) -> dict:
    if len(raw) < N31R_HDR_SIZE:
        raise ValueError(f"Report too short ({len(raw)} bytes)")
    vals = struct.unpack_from(N31R_HDR_FMT, raw, 0)
    magic = vals[0]
    if magic != N31R_MAGIC:
        raise ValueError(f"Invalid N31R magic 0x{magic:08x} (expected 0x{N31R_MAGIC:08x})")
    hdr = {
        "magic": vals[0],
        "version": vals[1],
        "mode": vals[2],
        "state": vals[3],
        "id_lo": [vals[4], vals[5]],
        "id_hi": [vals[6], vals[7]],
        "proto_ver": vals[8],
        "num_ces": vals[9],
        "ce_map": list(vals[10:14]),
        "dies_per_ce": vals[14],
        "num_banks": vals[15],
        "die_blocks": vals[16],
        "pages_per_block": vals[17],
        "page_bits": vals[18],
        "block_bits": vals[19],
        "die_shift": vals[20],
        "sects_per_page": vals[21],
        "max_index_pages": vals[22],
        "max_ckpt_blk": vals[23],
        "max_ckpt_seq": (vals[25] << 32) | vals[24],
        "elapsed_us": vals[26],
        "target_count": vals[27],
        "erased_count": vals[28],
        "post_ckpt_m0": vals[29],
        "target_bands": list(vals[30:62]),
        "target_status": list(vals[62:94]),
    }
    blks = []
    n_blks = min(hdr["die_blocks"], N31R_MAX_BLOCKS)
    for b in range(n_blks):
        off = N31R_HDR_SIZE + b * N31R_BLK_SIZE
        if off + N31R_BLK_SIZE > len(raw):
            break
        u = struct.unpack_from(N31R_BLK_FMT, raw, off)
        p0_m0, p0_m1, p0_m2, p0_m3, lp_m0, lp_m1, lp_m2, lp_m3, p0_rc, lp_rc, flags, _ = u
        seq0 = (p0_m1 << 16) | ((p0_m0 >> 16) & 0xFFFF)
        blks.append({
            "band": b,
            "p0_m0": p0_m0, "p0_m1": p0_m1, "p0_m2": p0_m2, "p0_m3": p0_m3,
            "lp_m0": lp_m0, "lp_m1": lp_m1, "lp_m2": lp_m2, "lp_m3": lp_m3,
            "p0_rc": p0_rc, "lp_rc": lp_rc, "flags": flags,
            "tag0": p0_m0 & 0xFF, "flg0": (p0_m0 >> 8) & 0xFF, "seq0": seq0,
        })
    return {"hdr": hdr, "blks": blks}


def analyze_report(report: dict) -> dict:
    """List post-checkpoint FTL bands to roll back to the latest checkpoint."""
    hdr = report["hdr"]
    blks = report["blks"]
    max_ckpt_seq = hdr["max_ckpt_seq"]
    max_ckpt_blk = hdr["max_ckpt_blk"]

    post = [
        b for b in blks
        if b["band"] >= 1
        and b["p0_rc"] == 0
        and not (b["flags"] & N31R_BLK_ANY_CKPT)
        and b["tag0"] in (META_TYPE_DATA, META_TYPE_INDEX)
        and b["seq0"] > max_ckpt_seq
        and (b["seq0"] - max_ckpt_seq) < 0x10000000
    ]
    post.sort(key=lambda x: x["seq0"])

    targets = []
    for i, b in enumerate(post):
        if b["band"] < 1 or (b["flags"] & N31R_BLK_ANY_CKPT):
            raise RuntimeError(f"Safety violation: target band {b['band']} failed checkpoint/band0 check")
        prev_seq = max_ckpt_seq if i == 0 else post[i - 1]["seq0"]
        jump = b["seq0"] - prev_seq
        idx_pages = None
        if b["lp_rc"] == 0 and (b["lp_m0"] & 0xFF) == META_TYPE_INDEX:
            idx_pages = (((b["lp_m0"] >> 8) & 0xFF) >> 1) // max(hdr["sects_per_page"], 1)
        targets.append({
            "band": b["band"],
            "seq": b["seq0"],
            "jump": jump,
            "m0": b["p0_m0"],
            "m1": b["p0_m1"],
            "lp_m0": b["lp_m0"],
            "closed": (b["lp_rc"] == 0 and (b["lp_m0"] & 0xFF) == META_TYPE_INDEX),
            "idx_pages": idx_pages,
            "oversized_index": bool(b["flags"] & N31R_BLK_OVERSZ_IDX),
            "all_banks_ios": bool(b["flags"] & N31R_BLK_IOS_BANKS),
        })

    # Safety: refuse if > 32 targets (sanity cap against unexpected FTL layouts)
    safe = len(targets) <= N31R_MAX_TARGETS
    return {
        "geometry": (
            f"{hdr['num_ces']}CE x {hdr['dies_per_ce']}Die ({hdr['num_banks']} banks) x "
            f"{hdr['die_blocks']} blk x {hdr['pages_per_block']} pg x {hdr['sects_per_page'] * 4} KiB "
            f"(PPN 0x{hdr['proto_ver']:06x}, max_index_pages={hdr['max_index_pages']})"
        ),
        "max_ckpt_blk": max_ckpt_blk,
        "max_ckpt_seq": max_ckpt_seq,
        "post_ckpt_count": len(post),
        "targets": targets,
        "safe": safe,
        "bricked_by_oversized_index": any(t["oversized_index"] for t in targets),
    }


def boot_uboot_dfu(wind3x: Path, uboot: Path, timeout: float = 120.0) -> None:
    if PID_UBOOT in _usb_pids():
        print("[dfu] U-Boot DFU (05ac:ff00) already active.")
        return

    if PID_DFU not in _usb_pids():
        print("\n=== iPod nano 7G DFU Recovery ===")
        print("Connect your iPod nano with a Lightning to USB-A cable (use a USB-C to USB-A")
        print("adapter if your Mac only has USB-C ports; USB-C to Lightning cables do not")
        print("support DFU mode).")
        print("\nPut your iPod nano into DFU Mode:")
        print("  1. Press and hold both Home + Power together (~8 seconds).")
        print("  2. When the screen goes black, keep holding both buttons for 3-5 more seconds.")
        print("  3. When the Apple logo appears, keep holding both until the screen goes black again.")
        print("  4. Once this tool detects DFU mode (screen stays black), release both buttons.")
        print("\nTip: pass --dry-run for a strictly read-only scan that never erases anything.")
        print(f"\nWaiting up to {int(timeout)}s for BootROM DFU (05ac:1234)...")
        if not _wait_for(lambda: PID_DFU in _usb_pids() or PID_UBOOT in _usb_pids(), timeout):
            raise RuntimeError("Timed out waiting for iPod nano in DFU mode (05ac:1234).")
        if PID_UBOOT in _usb_pids():
            return

    print("[dfu] BootROM DFU detected (05ac:1234). Launching wInd3x + U-Boot...")
    time.sleep(0.8)
    for attempt in range(1, 3):
        r = subprocess.run(
            [str(wind3x), "cfw", "run", str(uboot)],
            cwd=str(BUILD_DIR),
            capture_output=True, text=True,
        )
        if r.stdout.strip():
            print(r.stdout.strip())
        if r.stderr.strip():
            print(r.stderr.strip())
        if _wait_for(lambda: PID_UBOOT in _usb_pids(), 15.0):
            print("[dfu] U-Boot DFU active (05ac:ff00).")
            return
        if attempt == 1 and PID_DFU in _usb_pids():
            # First run caches the decrypted WTF image and may time out; retry once.
            print("[dfu] First-run WTF cache created; retrying wInd3x automatically...")
            time.sleep(1.5)
            continue
        break
    raise RuntimeError(
        "U-Boot DFU (05ac:ff00) did not appear after wInd3x. "
        "Re-enter DFU mode (Home + Power) and run './start unbrick' again."
    )


def uboot_exec_and_fetch(payload_bin: Path, label: str, wait_timeout: float = 180.0) -> bytes:
    dev = dfu.find_device(timeout=20.0)
    try:
        dev.set_configuration()
    except Exception:
        pass
    data = payload_bin.read_bytes()
    print(f"[uboot] Downloading {payload_bin.name} ({len(data)} bytes) to alt 0...")
    dfu.dfu_download(dev, 0, data)
    print(f"[uboot] Executing {label}...")
    dfu.dfu_detach(dev)
    time.sleep(1.5)
    t0 = time.monotonic()
    dev = None
    while time.monotonic() - t0 < wait_timeout:
        try:
            dev = dfu.find_device(timeout=3.0)
            break
        except Exception:
            time.sleep(0.5)
    if dev is None:
        raise RuntimeError(f"U-Boot DFU did not return within {wait_timeout}s after {label}")
    try:
        dev.set_configuration()
    except Exception:
        pass
    print(f"[uboot] Reading 256 KiB report from alt 1 (logbuf)...")
    return dfu.dfu_upload(dev, 1, None)


def uboot_reboot() -> bool:
    """Trigger U-Boot reset via DFU detach when no payload is staged."""
    try:
        dev = dfu.find_device(timeout=5.0)
        try:
            dev.set_configuration()
        except Exception:
            pass
        dfu.dfu_detach(dev)
        print("[uboot] Rebooting iPod nano back into nanoOS...")
        return True
    except Exception as e:
        print(f"[uboot] Auto-reboot skipped ({e}). Hold Home + Power to reboot manually.")
        return False


def print_analysis(analysis: dict) -> None:
    print("\n================ NAND RECOVERY ANALYSIS ================")
    print(f"Geometry              : {analysis['geometry']}")
    print(f"Latest checkpoint     : Band {analysis['max_ckpt_blk']} (seq=0x{analysis['max_ckpt_seq']:x})")
    print(f"Post-checkpoint bands : {analysis['post_ckpt_count']}")
    targets = analysis["targets"]
    if not targets:
        print("Result                : CLEAN - no post-checkpoint bands found; flash is already at latest checkpoint.")
    else:
        print(f"Rollback targets      : {len(targets)} post-checkpoint band(s) to roll back to Band {analysis['max_ckpt_blk']}:")
        for t in targets:
            state = f"CLOSED(idx={t['idx_pages']}pg{' OVERSIZED!' if t['oversized_index'] else ''})" if t["closed"] else "OPEN"
            kind = " iOS" if (t["all_banks_ios"] or t["oversized_index"] or t.get("jump", 0) >= 0x4000) else ""
            print(f"  - Band {t['band']:4d}: seq=0x{t['seq']:010x} m0=0x{t['m0']:08x} m1=0x{t['m1']:08x} [{state}{kind}]")
    print("========================================================\n")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dry-run", "--selftest", dest="dry_run", action="store_true",
                    help="Read-only scan & verification only (compiles payload with ENABLE_ERASE=0)")
    ap.add_argument("--analyze-report", type=Path, default=None,
                    help="Offline analysis of a saved scan_report.bin")
    ap.add_argument("--yes-erase", action="store_true",
                    help="Non-interactive confirmation for live erase")
    ap.add_argument("--no-reboot", action="store_true",
                    help="Leave the device in U-Boot DFU instead of auto-rebooting when done")
    ap.add_argument("--timeout", type=float, default=120.0,
                    help="Seconds to wait for DFU mode (default: 120)")
    args = ap.parse_args()

    if args.analyze_report:
        raw = args.analyze_report.read_bytes()
        rep = parse_n31r_report(raw)
        analysis = analyze_report(rep)
        print_analysis(analysis)
        return 0

    atexit.register(resume_macos_agents)
    for sig in (signal.SIGINT, signal.SIGTERM):
        signal.signal(sig, lambda s, f: (resume_macos_agents(), sys.exit(128 + s)))

    pause_macos_agents()

    wind3x = ensure_wind3x()
    uboot = ensure_uboot()
    scan_bin = build_payload(enable_erase=False)
    print(f"[build] Read-only scan payload ready: {scan_bin} ({scan_bin.stat().st_size} bytes)")

    run_dir = BUILD_DIR / "unbrick_runs" / datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    run_dir.mkdir(parents=True, exist_ok=True)

    boot_uboot_dfu(wind3x, uboot, timeout=args.timeout)
    raw = uboot_exec_and_fetch(scan_bin, "read-only NAND scan")
    (run_dir / "scan_report.bin").write_bytes(raw)

    rep = parse_n31r_report(raw)
    hdr = rep["hdr"]
    if hdr["state"] != 0:
        raise RuntimeError(f"NAND scan reported error state 0x{hdr['state']:x} (CEs={hdr['num_ces']}, proto=0x{hdr['proto_ver']:x})")
    print(f"[scan] Completed in {hdr['elapsed_us'] / 1e6:.2f}s "
          f"(ID0={hdr['id_lo'][0]:08x}:{hdr['id_hi'][0]:08x}, ID1={hdr['id_lo'][1]:08x}:{hdr['id_hi'][1]:08x})")

    analysis = analyze_report(rep)
    (run_dir / "analysis.json").write_text(json.dumps(analysis, indent=2) + "\n")
    print_analysis(analysis)
    print(f"[log] Saved scan report & analysis to {run_dir}")

    if args.dry_run:
        print("[dry-run] Read-only selftest complete. Zero flash writes were compiled or issued.")
        if not args.no_reboot:
            uboot_reboot()
        else:
            print("Hold Home + Power until the Apple logo appears to reboot back into nanoOS.")
        return 0

    targets = analysis["targets"]
    if not targets:
        print("[done] Nothing to erase.")
        if not args.no_reboot:
            uboot_reboot()
        else:
            print("Hold Home + Power to reboot your iPod.")
        return 0

    if not analysis["safe"]:
        print(f"ERROR: Found {len(targets)} suspect bands (exceeds safety cap {N31R_MAX_TARGETS}). Aborting without erasing.")
        return 1

    # Erase newest-first
    erase_order = list(reversed(targets))
    if not args.yes_erase:
        print("Ready to erase ONLY the post-checkpoint bands listed above.")
        print("Your music, photos, settings, and latest nanoOS checkpoint will NOT be touched.")
        ans = input("Type ERASE in all caps to proceed (anything else aborts): ").strip()
        if ans != "ERASE":
            print("Aborted - nothing was modified.")
            if not args.no_reboot:
                uboot_reboot()
            return 0

    erase_bin = build_payload(enable_erase=True, targets=erase_order)
    print(f"[build] Targeted erase payload ready: {erase_bin} ({erase_bin.stat().st_size} bytes, {len(erase_order)} target(s))")
    raw_post = uboot_exec_and_fetch(erase_bin, f"erase of {len(erase_order)} band(s)")
    (run_dir / "post_erase_report.bin").write_bytes(raw_post)
    rep_post = parse_n31r_report(raw_post)
    ph = rep_post["hdr"]
    if ph["state"] != 0 or ph["erased_count"] != len(erase_order):
        raise RuntimeError(
            f"Erase failed or incomplete: state=0x{ph['state']:x} erased={ph['erased_count']}/{len(erase_order)} "
            f"statuses={ph['target_status'][:len(erase_order)]}"
        )
    ckpt_ok = (ph["post_ckpt_m0"] & 0xFF) == META_TYPE_CKPT
    print(f"[ok] Erased & verified blank: {ph['erased_count']}/{len(erase_order)} band(s)!")
    print(f"[ok] Post-erase checkpoint Band {ph['max_ckpt_blk']} intact: m0=0x{ph['post_ckpt_m0']:08x} ({'OK' if ckpt_ok else 'WARNING'})")
    print("\nRECOVERY COMPLETE!")
    if not args.no_reboot:
        uboot_reboot()
        print("  If your iPod does not reboot automatically, hold Home + Power until the Apple logo appears.")
    else:
        print("  Hold Home + Power until the Apple logo appears to boot back into nanoOS.")
    print("  If Auto-Boot to iOS was enabled, hold Volume Up as soon as the Apple logo")
    print("  appears so your iPod stays in nanoOS, then update xnu_ios.bin and NanoApps.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

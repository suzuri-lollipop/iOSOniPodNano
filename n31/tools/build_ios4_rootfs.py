#!/usr/bin/env python3
"""
Reproducible iOS 4.2.1 (iPod2,1 8C148) RootFS Image Builder for iPod nano 7G (N31).

Starts from an unmodified Apple iPod2,1_4.2.1_8C148_Restore.ipsw and produces a
clean, bootable, Case-sensitive Journaled HFS+ filesystem image (`ios4.img`)
ready for internal NAND persistence on real iPod nano 7G hardware and NanoEmu.

Usage:
    python3 n31/tools/build_ios4_rootfs.py \\
        --ipsw /path/to/iPod2,1_4.2.1_8C148_Restore.ipsw \\
        --out build/n31_ios4_root.hfs \\
        [--size-mb 900] \\
        [--copy-to-ipod]
"""
import argparse
try:
    import fcntl  # macOS only; Windows uses FlushFileBuffers
except ImportError:
    fcntl = None
import os
from pathlib import Path
import sys as _n31_sys
_n31_sys.path.insert(0, str(Path(__file__).resolve().parent))
import n31_media_sync
import sys as _sys
if str(Path(__file__).resolve().parent) not in _sys.path:
    _sys.path.insert(0, str(Path(__file__).resolve().parent))
from ipsw_fetch import default_ipsw_path, ensure_ipsw
import plistlib
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

IS_WINDOWS = os.name == "nt"

N31 = Path(__file__).resolve().parent.parent
REPO = N31.parent
BUILD = REPO / "build"

IPSW_URL = "https://secure-appldnld.apple.com/iPhone4/061-9855.20101122.Lrft6/iPod2,1_4.2.1_8C148_Restore.ipsw"
ROOTFS_DMG_NAME = "038-0014-002.dmg"
ROOTFS_VFDECRYPT_KEY = (
    "519ec112b4af0a65eab6ea65b222c5b7f605ce52ad9195640e3309de58dd54ab0a0c9607"
)

# Lean set of LaunchDaemons kept for 64 MiB DRAM efficiency & fast boot
KEPT_LAUNCH_DAEMONS = {
    "com.apple.BTServer.plist",
    "com.apple.SCHelper-embedded.plist",
    "com.apple.SpringBoard.plist",
    "com.apple.UIKit.pasteboardd.plist",
    "com.apple.assetsd.plist",
    "com.apple.configd.plist",
    "com.apple.lsd.plist",
    "com.apple.mDNSResponder.plist",
    "com.apple.mDNSResponderHelper.plist",
    "com.apple.mediacontrold.plist",
    "com.apple.mediaremoted.plist",
    "com.apple.mediaserverd.plist",
    "com.apple.mobile.installd.plist",
    "com.apple.mobile.lockbot.plist",
    "com.apple.mobile.lockdown.plist",
    "com.apple.mtmergeprops.plist",
    "com.apple.notifyd.plist",
    "com.apple.search.appindexer.plist",
    "com.apple.searchd.plist",
    "com.apple.securityd.plist",
    "com.apple.syslogd.plist",
}

# Verified ARM binary patches for iPod2,1 4.2.1 (8C148)
LOCKDOWND_PATCHES = [
    # (file_offset, expected_orig_bytes, replacement_bytes, description)
    (0x4B58, bytes([0x5E, 0xFC, 0x01, 0xEB]), bytes([0x00, 0x00, 0xA0, 0xE3]), "mov r0, #0 (activation check)"),
    (0xA63C, bytes([0xF0, 0x40, 0x2D, 0xE9, 0x0C, 0x70, 0x8D, 0xE2]),
             bytes([0x00, 0x00, 0xE0, 0xE3, 0x1E, 0xFF, 0x2F, 0xE1]), "mvn r0, #0; bx lr (unlock check)"),
    (0xAFE0, bytes([0x30, 0x00, 0x00, 0x0A]), bytes([0x00, 0x00, 0xA0, 0xE1]), "nop (pair/activation gate)"),
]

INSTALLD_PATCHES = [
    (0x4124, bytes([0x0E, 0x00, 0x00, 0x1A]), bytes([0x00, 0x00, 0xA0, 0xE1]), "nop (allow unsigned/decrypted IPAs)"),
]

# Allow SpringBoard screenshots to save to Camera Roll / Photos.app without locationd / SecTask entitlements
ASSETSD_PATCHES = [
    (0x7508, bytes.fromhex("10d04de2b0402de9"), bytes.fromhex("0100a0e31eff2fe1"),
     "HasEntitlement -> mov r0, #1; bx lr"),
    (0x4EA4, bytes.fromhex("01a0a003"), bytes.fromhex("00a0a003"),
     "RequestTranslatorServicePort null-task -> r10=0 (grantServicePortRequest)"),
    (0x4EC4, bytes.fromhex("01a0a003"), bytes.fromhex("00a0a003"),
     "RequestTranslatorServicePort no-entitlement -> r10=0 (grantServicePortRequest)"),
    (0x4CE8, bytes.fromhex("8d1000eb004050e2"), bytes.fromhex("0240a0e3230000ea"),
     "GetClientAccessState -> mov r4, #2; b 0x4d80 (always granted)"),
]

# Fix BLUEmagic 2.1 A2DP RTP timestamp bug (blueth4w): BTServer adds milliseconds (~2.90/frame)
# instead of audio samples (128/frame SBC, 1024/frame AAC), causing AirPods Pro/modern BT sinks
# to silently drop the A2DP audio stream. Keeps mach_wait_until pacing (d9) untouched.
BTSERVER_PATCHES = [
    (
        0x9DAD8,
        bytes.fromhex("903a05ee657bb8ee908a05ee656bb8ee097b06eec77bbcee007a82ed"),
        bytes.fromhex("14009de5020050e30835830088338310003082e50000a0e10000a0e1"),
        "A2DPService::SendThread RTP timestamp in audio samples (SBC*128 / AAC*1024)",
    ),
    (
        0x140C9C,
        bytes.fromhex("03040000"),
        bytes.fromhex("fb1c0000"),
        "SystemSettings PID 0x1290 fallback: enable A2DP | AVRCP | HID | PAN-U (NET_CONS 0x1000)",
    ),
    (
        0x140CA8,
        bytes.fromhex("d80c0000"),
        bytes.fromhex("f81c0000"),
        "SystemSettings PID 0x1293 (N72): enable HID (0x0020) | PAN-U (NET_CONS 0x1000)",
    ),
]

# Skip registering nonexistent IOAudio2TransformerStream HW codecs in AudioCodecs
# so AVAudioPlayer / Music / AudioQueue automatically use Apple's 'appl' SW AAC/MP3/ALAC decoders.
# Also patch QuartzCore IOMFBDisplay::begin_update (0x346ed6f4) from 'BGRA' -> 'L565' so
# CARenderServer renders directly into the native 16-bpp RGB565 primary IOSurface (2x less mDDR BW, +414 KiB RAM).
DYLD_CACHE_PATCHES = [
    (0x048FFDA0, bytes([0x56, 0x00, 0x00, 0x1A]), bytes([0x56, 0x00, 0x00, 0xEA]), "b #344 (AudioCodecs SW AAC/MP3/ALAC)"),
    (0x048FFF4C, bytes([0x58, 0x00, 0x00, 0x1A]), bytes([0x58, 0x00, 0x00, 0xEA]), "b #352 (AudioCodecs SW HE-AAC 'aach'/'aacp')"),
    (0x046ED6F4, bytes([0x41, 0x52, 0x47, 0x42]), bytes([0x35, 0x36, 0x35, 0x4C]), "QuartzCore IOMFBDisplay pixel_format 'BGRA' -> 'L565'"),
    # Fix Photos.app / screenshots on XNU without Sandbox.kext (sandbox_check() returns -1 -> sIsReadOnly=YES -> ALAssetsLibraryErrorDomain -3310)
    (0x03CA68F0, bytes.fromhex("b0402de908708de2"), bytes.fromhex("0100a0e31eff2fe1"), "PhotoLibraryServices processCanWriteSandboxForPath: -> YES"),
    (0x03CA6940, bytes.fromhex("b0402de908708de2"), bytes.fromhex("0100a0e31eff2fe1"), "PhotoLibraryServices processCanReadSandboxForPath: -> YES"),
    (0x0569E0DC, bytes.fromhex("b0402de908708de2"), bytes.fromhex("0100a0e31eff2fe1"), "PhotoLibrary processCanWriteSandboxForPath: -> YES"),
    (0x0575AEFC, bytes.fromhex("b0402de908708de2"), bytes.fromhex("0100a0e31eff2fe1"), "PhotoLibrary processCanReadSandboxForPath: -> YES"),
    (0x03CADDD0, bytes.fromhex("0020a0e3"), bytes.fromhex("0120a0e3"), "PhotoLibraryServices -[PLPhotoLibrary init] loadDatabaseCreateForMigration:YES"),
    (0x0569DEA8, bytes.fromhex("0020a0e3"), bytes.fromhex("0120a0e3"), "PhotoLibrary -[PLPhotoLibrary init] loadDatabaseCreateForMigration:YES"),
    (0x00086500, bytes.fromhex("90402de904708de2"), bytes.fromhex("0100a0e31eff2fe1"), "MusicLibrary MLSSqliteVFS CBK check -> return YES"),
    (0x00009CA4, bytes.fromhex("80402de900708de2"), bytes.fromhex("0000a0e31eff2fe1"), "MusicLibrary _MLSDatabaseInitializedVFSName -> NULL (standard SQLite VFS)"),
    (0x0000A85C, bytes.fromhex("f0402de90c708de2"), bytes.fromhex("7000efe61eff2fe1"), "MusicLibrary __MLSSqliteVFSFileApplyGlobalOpenFileCheck -> pass-through"),
]


def run(cmd, **kw):
    print("+", " ".join(str(x) for x in cmd))
    return subprocess.run([str(x) for x in cmd], check=True, **kw)


def ensure_vfdecrypt() -> Path:
    if IS_WINDOWS:
        return None  # pure-Python n31_dmg.vfdecrypt_file is used instead
    BUILD.mkdir(parents=True, exist_ok=True)
    out = BUILD / "vfdecrypt"
    src = N31 / "tools/vfdecrypt.c"
    if not out.exists() or out.stat().st_mtime < src.stat().st_mtime:
        run(["cc", "-O2", src, "-o", out])
    return out


def ensure_bluetool(ld_wrapper: Path) -> Path | None:
    if IS_WINDOWS:
        # ARM Mach-O link needs ld64 (macOS) or CI release assets; the
        # standalone bluetool is optional, boot does not depend on it.
        out = BUILD / "n31_bluetool"
        if out.exists():
            return out
        print("  [note] n31_bluetool not present on Windows (optional; "
              "fetch from CI release assets to enable Bluetooth tool)")
        return None
    BUILD.mkdir(parents=True, exist_ok=True)
    out = BUILD / "n31_bluetool"
    obj = BUILD / "n31_bluetool.o"
    src = N31 / "tools/n31_bluetool.c"
    if not out.exists() or out.stat().st_mtime < src.stat().st_mtime:
        run([
            "clang", "-target", "armv6-apple-ios4.0", "-O2",
            "-fno-builtin", "-fno-stack-protector", "-c", src, "-o", obj,
        ])
        run([
            "clang", "-target", "armv6-apple-ios4.0", "-nostdlib", "-e", "__start",
            f"-fuse-ld={ld_wrapper}", "-Wl,-ios_version_min,4.0",
            obj, "-o", out,
        ])
    return out


def patch_binary(path: Path, patches: list[tuple[int, bytes, bytes, str]]):
    data = bytearray(path.read_bytes())
    for off, orig, repl, desc in patches:
        cur = bytes(data[off:off + len(orig)])
        if cur == repl:
            print(f"  [patch] {path.name} @ 0x{off:x}: already patched ({desc})")
            continue
        if cur != orig:
            raise RuntimeError(
                f"{path.name} @ 0x{off:x} mismatch! expected {orig.hex()}, got {cur.hex()} ({desc})"
            )
        data[off:off + len(repl)] = repl
        print(f"  [patch] {path.name} @ 0x{off:x}: applied ({desc})")
    path.write_bytes(data)


def attach_raw(img: Path, readonly: bool = False) -> str:
    cmd = ["hdiutil", "attach", "-nomount", "-imagekey", "diskimage-class=CRawDiskImage"]
    if readonly:
        cmd.append("-readonly")
    cmd.append(str(img))
    out = subprocess.check_output(cmd, text=True).strip()
    return out.splitlines()[0].split()[0]


def detach_dev(dev: str):
    subprocess.run(["hdiutil", "detach", dev], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)


def extract_hfs_partition(cdr_img: Path, out_hfs: Path):
    """Extract the raw HFSX partition from Apple's UDTO-converted rootfs image."""
    with open(cdr_img, "rb") as f:
        hdr = f.read(16384)
    # Check if already raw HFS+ (signature at +1024)
    if hdr[1024:1026] in (b"H+", b"HX"):
        shutil.copyfile(cdr_img, out_hfs)
        return
    # Scan Apple Partition Map (512B blocks) for Apple_HFS
    start_sec = cnt_sec = 0
    for blk in range(1, 32):
        off = blk * 512
        if hdr[off:off + 2] != b"PM":
            break
        ptype = hdr[off + 48:off + 80].split(b"\x00", 1)[0]
        if ptype in (b"Apple_HFS", b"Apple_HFSX"):
            start_sec, cnt_sec = struct.unpack_from(">II", hdr, off + 8)
            break
    if not cnt_sec:
        raise RuntimeError(f"Could not locate Apple_HFS partition in {cdr_img}")
    print(f"[2/6] Extracting raw HFSX partition: start={start_sec}*512 cnt={cnt_sec}*512 ({cnt_sec*512//1048576} MiB)")
    with open(cdr_img, "rb") as fi, open(out_hfs, "wb") as fo:
        fi.seek(start_sec * 512)
        rem = cnt_sec * 512
        while rem > 0:
            chunk = fi.read(min(rem, 4 * 1024 * 1024))
            if not chunk:
                break
            fo.write(chunk)
            rem -= len(chunk)


def apply_n31_patches(root: Path, bluetool_bin: Path, patchram_hcd: Path, keep_lockscreen: bool):
    print("[4/6] Applying N31 iOS 4.2.1 rootfs patches...")

    # 1. /private/etc/fstab
    (root / "private/etc/fstab").write_text("/dev/disk0 / hfs rw,noatime 0 0\n")

    # 2. Prune heavy/cellular/crash LaunchDaemons
    ld_dir = root / "System/Library/LaunchDaemons"
    removed = 0
    for p in sorted(ld_dir.glob("*.plist")):
        if p.name not in KEPT_LAUNCH_DAEMONS and not n31_media_sync.is_sync_daemon_plist(p.name):
            p.unlink()
            removed += 1
    print(f"  [daemons] kept {len(KEPT_LAUNCH_DAEMONS)}, removed {removed} unused LaunchDaemons")

    # 3. SpringBoard LaunchDaemon: enable OpenGL ES / MBX hardware path, disable broken MBX2D offscreen
    sb_ld = ld_dir / "com.apple.SpringBoard.plist"
    sb_pl = plistlib.loads(sb_ld.read_bytes())
    sb_pl["EnvironmentVariables"] = {
        "CA_ENABLE_OGL": "1",
        "CA_AUTO_ENABLE_OGL": "1",
        "CA_DISABLE_DIRTY_REGIONS": "1",
        "CA_ENABLE_MBX2D": "0",
        "CA_ENABLE_TILING": "0",
    }
    sb_pl["ThrottleInterval"] = 5
    sb_pl["StandardOutPath"] = "/dev/console"
    sb_pl["StandardErrorPath"] = "/dev/console"
    sb_ld.write_bytes(plistlib.dumps(sb_pl, fmt=plistlib.FMT_BINARY))

    # 4. SpringBoard N72AP capabilities: enable armv7, multitasking, wallpaper
    n72_path = root / "System/Library/CoreServices/SpringBoard.app/N72AP.plist"
    n72 = plistlib.loads(n72_path.read_bytes())
    caps = n72.setdefault("capabilities", {})
    caps["armv7"] = True
    caps["multitasking"] = True
    caps["homescreen-wallpaper"] = True
    n72_path.write_bytes(plistlib.dumps(n72, fmt=plistlib.FMT_BINARY))

    # 5. SpringBoard mobile preferences (disable auto-lock & reorder popup)
    mob_prefs = root / "private/var/mobile/Library/Preferences"
    mob_prefs.mkdir(parents=True, exist_ok=True)
    sb_user = {
        "SBAutoLockTime": -1,
        "SBDidShowReorderText": True,
        "SBDontLockAfterCrash": True,
        "SBPlatformName": "N72AP",
    }
    if not keep_lockscreen:
        sb_user["SBDontLockEver"] = True
    (mob_prefs / "com.apple.springboard.plist").write_bytes(
        plistlib.dumps(sb_user, fmt=plistlib.FMT_BINARY)
    )
    (mob_prefs / ".GlobalPreferences.plist").write_bytes(
        plistlib.dumps({"AppleLanguages": ["en"], "AppleLocale": "en_US"}, fmt=plistlib.FMT_BINARY)
    )

    # 6. Binary patches: lockdownd (activation), installd (3rd-party IPAs), BTServer (AirPods A2DP RTP), dyld cache
    patch_binary(root / "usr/libexec/lockdownd", LOCKDOWND_PATCHES)
    patch_binary(root / "usr/libexec/installd", INSTALLD_PATCHES)
    patch_binary(root / "usr/sbin/BTServer", BTSERVER_PATCHES)
    assetsd_bin = root / "System/Library/Frameworks/AssetsLibrary.framework/Support/assetsd"
    if assetsd_bin.exists():
        patch_binary(assetsd_bin, ASSETSD_PATCHES)
    dyld_cache = root / "System/Library/Caches/com.apple.dyld/dyld_shared_cache_armv6"
    if dyld_cache.exists():
        patch_binary(dyld_cache, DYLD_CACHE_PATCHES)

    # 7. Lockdown Services.plist: add com.apple.afc2
    svc_path = root / "System/Library/Lockdown/Services.plist"
    svcs = plistlib.loads(svc_path.read_bytes())
    svcs["com.apple.afc2"] = {
        "AllowUnactivatedService": True,
        "Label": "com.apple.afc2",
        "ProgramArguments": ["/usr/libexec/afcd", "--lockdown", "-d", "/"],
    }
    svc_path.write_bytes(plistlib.dumps(svcs, fmt=plistlib.FMT_BINARY))

    # 8. Pre-activated Lockdown state directories
    ld_root = root / "private/var/root/Library/Lockdown"
    for sub in ("activation_records", "escrow_records", "pair_records"):
        (ld_root / sub).mkdir(parents=True, exist_ok=True)
    (ld_root / "data_ark.plist").write_bytes(
        plistlib.dumps(
            {"com.apple.mobile.lockdown_cache-ActivationState": "Activated"},
            fmt=plistlib.FMT_BINARY,
        )
    )

    # 9. Bluetooth: standalone N31 BlueTool + BCM2076B1 PatchRAM + BTServer LaunchDaemon
    bt_dst = root / "usr/sbin/BlueTool"
    if bluetool_bin is not None:
        shutil.copyfile(bluetool_bin, bt_dst)
        os.chmod(bt_dst, 0o755)

    fw_dir = root / "usr/share/firmware/bluetooth"
    fw_dir.mkdir(parents=True, exist_ok=True)
    if patchram_hcd and Path(patchram_hcd).is_file():
        shutil.copyfile(patchram_hcd, fw_dir / "bcm2076b1_patchram.hcd")
    else:
        print("  [note] bcm2076b1_patchram.hcd not present; Bluetooth hardware firmware skipped")

    bts_ld = ld_dir / "com.apple.BTServer.plist"
    bts = plistlib.loads(bts_ld.read_bytes())
    bts["Disabled"] = False
    bts["RunAtLoad"] = True
    bts["StandardOutPath"] = "/var/tmp/btserver.log"
    bts["StandardErrorPath"] = "/var/tmp/btserver.log"
    bts_ld.write_bytes(plistlib.dumps(bts, fmt=plistlib.FMT_BINARY))

    bt_pref_bytes = plistlib.dumps({"Powered": False}, fmt=plistlib.FMT_BINARY)
    # Seed valid SystemConfiguration preferences.plist with CurrentSet + en0 DHCP service
    # so configd/IPConfiguration brings up en0 (Bluetooth PAN-U Personal Hotspot) immediately
    # and BTServer (mobile UID 501) succeeds on SCNetworkSetCopyCurrent + SCPreferencesLock!
    sc_set_id = "00000000-0000-0000-0000-000000000001"
    sc_svc_id = "00000000-0000-0000-0000-000000000002"
    sc_prefs_bytes = plistlib.dumps({
        "CurrentSet": f"/Sets/{sc_set_id}",
        "NetworkServices": {
            sc_svc_id: {
                "DNS": {},
                "IPv4": {"ConfigMethod": "DHCP"},
                "IPv6": {"ConfigMethod": "Automatic"},
                "Interface": {
                    "DeviceName": "en0",
                    "Hardware": "Ethernet",
                    "Type": "Ethernet",
                    "UserDefinedName": "Bluetooth PAN",
                },
                "Proxies": {"ExceptionsList": ["*.local", "169.254/16"], "FTPPassive": 1},
                "UserDefinedName": "Bluetooth PAN",
            },
        },
        "Sets": {
            sc_set_id: {
                "Network": {
                    "Global": {
                        "IPv4": {"ServiceOrder": [sc_svc_id]},
                    },
                    "Interface": {
                        "en0": {"__LINK__": f"/NetworkServices/{sc_svc_id}/Interface"},
                    },
                    "Service": {
                        sc_svc_id: {"__LINK__": f"/NetworkServices/{sc_svc_id}"},
                    },
                },
                "UserDefinedName": "Automatic",
            },
        },
        "System": {
            "Network": {"HostNames": {"LocalHostName": "iPod-nano"}},
            "System": {"ComputerName": "iPod nano", "ComputerNameEncoding": 0, "HostName": "iPod-nano"},
        },
    }, fmt=plistlib.FMT_XML)
    for pref_dir in (
        root / "Library/Preferences/SystemConfiguration",
        root / "private/var/preferences/SystemConfiguration",
    ):
        pref_dir.mkdir(parents=True, exist_ok=True)
        os.chmod(pref_dir, 0o777)
        (pref_dir / "com.apple.MobileBluetooth.plist").write_bytes(bt_pref_bytes)
        os.chmod(pref_dir / "com.apple.MobileBluetooth.plist", 0o666)
        (pref_dir / "preferences.plist").write_bytes(sc_prefs_bytes)
        os.chmod(pref_dir / "preferences.plist", 0o666)

    # Enable Bluetooth PAN-U (Personal Hotspot), A2DP, AVRCP, HID in BTServer debug settings
    bt_dbg_bytes = plistlib.dumps({
        "netConsumer": {"ServiceSettings": "TRUE"},
        "a2dp": {"ServiceSettings": "TRUE"},
        "avrcp": {"ServiceSettings": "TRUE"},
        "hid": {"ServiceSettings": "TRUE"},
    }, fmt=plistlib.FMT_BINARY)
    for dbg_dir in (
        root / "private/var/root/Library/Preferences",
        root / "Library/Preferences",
    ):
        dbg_dir.mkdir(parents=True, exist_ok=True)
        (dbg_dir / "com.apple.MobileBluetooth.debug.plist").write_bytes(bt_dbg_bytes)

    # Install built-in RAM-efficient TLS 1.2/1.3 dylib (libn31tls.dylib) + CA bundle if built
    tls_src = BUILD / "libn31tls.dylib"
    if tls_src.exists():
        tls_dst = root / "usr/lib/libn31tls.dylib"
        shutil.copyfile(tls_src, tls_dst)
        os.chmod(tls_dst, 0o755)
        ssl_dir = root / "private/etc/ssl"
        ssl_dir.mkdir(parents=True, exist_ok=True)
        mac_ca = Path("/etc/ssl/cert.pem")
        if not mac_ca.exists() and not IS_WINDOWS:
            pass
        if not mac_ca.exists() and IS_WINDOWS:
            try:
                import certifi
                mac_ca = Path(certifi.where())
            except Exception:
                mac_ca = Path("/nonexistent")
        if mac_ca.exists():
            # Filter to essential modern web roots (~15 CAs, ~25 KiB vs 280 KiB) for 64 MiB DRAM efficiency
            want_roots = (
                "ISRG Root", "DigiCert Global Root", "DigiCert High Assurance EV",
                "GTS Root R", "GlobalSign Root", "GlobalSign", "USERTrust",
                "Sectigo", "Baltimore CyberTrust", "Amazon Root CA",
                "Apple Root CA", "Starfield Services Root", "Go Daddy Root",
                "COMODO", "Entrust Root", "Cloudflare",
            )
            pem_txt = mac_ca.read_text(errors="ignore")
            kept = []
            chunks = pem_txt.split("-----END CERTIFICATE-----")
            for ch in chunks:
                if "-----BEGIN CERTIFICATE-----" not in ch:
                    continue
                if any(w in ch for w in want_roots):
                    kept.append(ch.strip() + "\n-----END CERTIFICATE-----\n")
            if kept:
                (ssl_dir / "n31_cacert.pem").write_text("\n".join(kept))
            else:
                shutil.copyfile(mac_ca, ssl_dir / "n31_cacert.pem")

    # 10. Celestial & AVFoundation N31 -> N72 symlinks for audio route lookup
    for fw in ("PrivateFrameworks/Celestial.framework", "Frameworks/AVFoundation.framework"):
        n31_link = root / "System/Library" / fw / "N31"
        if (root / "System/Library" / fw / "N72").exists() and not n31_link.exists() and not n31_link.is_symlink():
            os.symlink("N72", n31_link)

    # 10b. Native 240x432 Zero-Copy UI layout adapter (/usr/lib/libn31ui.dylib)
    # Note: iOS 4 launchd ignores /etc/launchd.conf; setting DYLD_INSERT_LIBRARIES in
    # com.apple.SpringBoard.plist injects cleanly into SpringBoard AND every UIKit app it launches
    # (with zero overhead on pure-C system daemons).
    n31ui_bin = BUILD / "libn31ui.dylib"
    if not n31ui_bin.exists():
        if IS_WINDOWS:
            print("  [warn] libn31ui.dylib missing (boot-critical UI adapter: "
                  "fetch from CI release assets into build/ and rebuild)")
        else:
            subprocess.run(["make", "-C", str(N31), str(n31ui_bin)], check=True)
    ui_dst = root / "usr/lib/libn31ui.dylib"
    dyld_libs = []
    if n31ui_bin.exists():
        shutil.copyfile(n31ui_bin, ui_dst)
        os.chmod(ui_dst, 0o755)
        dyld_libs.append("/usr/lib/libn31ui.dylib")
    if (root / "usr/lib/libn31tls.dylib").exists():
        dyld_libs.append("/usr/lib/libn31tls.dylib")
    sb_ld_path = ld_dir / "com.apple.SpringBoard.plist"
    sb_ld_cur = plistlib.loads(sb_ld_path.read_bytes())
    if dyld_libs:
        sb_ld_cur.setdefault("EnvironmentVariables", {})["DYLD_INSERT_LIBRARIES"] = ":".join(dyld_libs)
    else:
        sb_ld_cur.setdefault("EnvironmentVariables", {}).pop("DYLD_INSERT_LIBRARIES", None)
        print("  [warn] DYLD_INSERT_LIBRARIES not injected (no n31 dylibs present)")
    sb_ld_path.write_bytes(plistlib.dumps(sb_ld_cur, fmt=plistlib.FMT_BINARY))

    # 10c. Native 240x432 3x3 Home Screen & 3-icon Dock (offline-first iOS 6 spirit):
    #      Page 1: Calendar, Photos, Contacts, Notes, Clock, Calculator, VoiceMemos, Maps, Settings
    #      Page 2: Mail, Weather, Stocks, YouTube, iTunes, App Store, Game Center
    #      Dock:   Music, Safari, Videos
    n72_plist = root / "System/Library/CoreServices/SpringBoard.app/N72AP.plist"
    if n72_plist.exists():
        n72_d = plistlib.loads(n72_plist.read_bytes())
        default_istate = {
            "buttonBar": [
                "com.apple.mobileipod-AudioPlayer",
                "com.apple.mobilesafari",
                "com.apple.mobileipod-VideoPlayer",
            ],
            "iconLists": [
                [
                    "com.apple.mobilecal",
                    "com.apple.mobileslideshow",
                    "com.apple.MobileAddressBook",
                    "com.apple.mobilenotes",
                    "com.apple.mobiletimer",
                    "com.apple.calculator",
                    "com.apple.VoiceMemos",
                    "com.apple.Maps",
                    "com.apple.Preferences",
                ],
                [
                    "com.apple.mobilemail",
                    "com.apple.weather",
                    "com.apple.stocks",
                    "com.apple.youtube",
                    "com.apple.MobileStore",
                    "com.apple.AppStore",
                    "com.apple.gamecenter",
                ],
            ],
        }
        n72_d["iconState"] = default_istate
        n72_d["iconState2"] = default_istate
        raw_n72 = plistlib.dumps(n72_d, fmt=plistlib.FMT_BINARY)
        n72_plist.write_bytes(raw_n72)
        (root / "System/Library/CoreServices/SpringBoard.app/N31AP.plist").write_bytes(raw_n72)

    # 10d. Prevent MobileMail from staying persistently resident in 64 MiB DRAM
    mail_info = root / "Applications/MobileMail.app/Info.plist"
    if mail_info.exists():
        mi = plistlib.loads(mail_info.read_bytes())
        mi["UIApplicationExitsOnSuspend"] = True
        mail_info.write_bytes(plistlib.dumps(mi, fmt=plistlib.FMT_BINARY))

    # 11. Standard mobile Media & Applications directories + DHCP leases + A2DP auto-route preference
    for d in (
        "private/var/mobile/Applications",
        "private/var/mobile/Library/Preferences",
        "private/var/mobile/Library/Spotlight",
        "private/var/mobile/Media/DCIM",
        "private/var/mobile/Media/DCIM/100APPLE",
        "private/var/mobile/Media/Photos",
        "private/var/mobile/Media/PhotoData",
        "private/var/mobile/Media/PhotoData/MISC",
        "private/var/tmp",
        "private/var/run",
        "private/var/db",
        "private/var/db/dhcpclient/leases",
        "Library/Preferences",
        "Library/Preferences/SystemConfiguration",
    ):
        (root / d).mkdir(parents=True, exist_ok=True)
    for d in (
        "private/var/mobile/Media/DCIM",
        "private/var/mobile/Media/DCIM/100APPLE",
        "private/var/mobile/Media/Photos",
        "private/var/mobile/Media/PhotoData",
        "private/var/mobile/Media/PhotoData/MISC",
        "private/var/mobile/Library/Spotlight",
        "private/var/tmp",
    ):
        os.chmod(root / d, 0o777)
    # CRITICAL: VirtualAudio.plugin @ 0x0670e8 only accepts CFNumber/CFString (NOT CFBoolean)!
    va_plist = plistlib.dumps({"AutoRouteToBluetoothA2DP": 1}, fmt=plistlib.FMT_BINARY)
    for vp in (
        root / "private/var/mobile/Library/Preferences/com.apple.audio.virtualaudio.plist",
        root / "Library/Preferences/com.apple.audio.virtualaudio.plist",
    ):
        vp.write_bytes(va_plist)
        os.chmod(vp, 0o644)

    n31_media_sync.configure_sync_and_media(root, 4)


def copy_to_ipod_safe(src: Path, dst: Path):
    """Copy ios4.img to /Volumes/iPod using unbuffered writes + 32 MiB F_FULLFSYNC rollovers."""
    total = src.stat().st_size
    print(f"[6/6] Safely copying {src.name} ({total // 1048576} MiB) -> {dst} (unbuffered + 32 MiB F_FULLFSYNC)...")
    done = 0
    since_sync = 0
    chunk_sz = 1024 * 1024

    def _flush(fo):
        if fcntl is not None:
            fcntl.fcntl(fo.fileno(), fcntl.F_FULLFSYNC)
        else:  # Windows: FlushFileBuffers
            import ctypes
            ctypes.windll.kernel32.FlushFileBuffers(int(fo._handle))

    with open(src, "rb") as fi, open(dst, "wb", buffering=0) as fo:
        while True:
            buf = fi.read(chunk_sz)
            if not buf:
                break
            fo.write(buf)
            done += len(buf)
            since_sync += len(buf)
            if since_sync >= 32 * 1024 * 1024:
                _flush(fo)
                since_sync = 0
                print(f"  synced {done // 1048576}/{total // 1048576} MiB", end="\r", flush=True)
        _flush(fo)
    print(f"\n  done ({done // 1048576} MiB synced cleanly).")


def _install_windows_metadata_shims(stage: Path, meta: dict):
    """Route os.chmod/os.symlink through the sidecar (NTFS can't store POSIX)."""
    stage = Path(stage)
    orig_chmod, orig_symlink = os.chmod, os.symlink

    def _rel(path):
        try:
            r = Path(os.path.relpath(str(path), str(stage))).as_posix()
        except ValueError:
            return None
        return "" if r == "." else r

    def chmod_shim(path, mode, **kw):
        rel = _rel(path)
        if rel is not None:
            ent = meta.setdefault(rel, {"k": "f"})
            ent["m"] = (ent.get("m", 0o100644) & ~0o7777) | (mode & 0o7777)
        try:
            orig_chmod(path, mode)
        except OSError:
            pass

    def symlink_shim(target, path, *a, **k):
        rel = _rel(path)
        meta[rel] = {"k": "l", "l": str(target), "u": 0, "g": 0, "t": 0,
                     "m": 0o120777}
        Path(str(path)).mkdir(parents=True, exist_ok=True)

    os.chmod = chmod_shim
    os.symlink = symlink_shim
    return orig_chmod, orig_symlink


def build_windows(args, patchram_hcd):
    """Windows pipeline: pure-Python decrypt/extract/patch/HFS+ build."""
    import json

    import n31_dmg
    import n31_hfs

    work = BUILD / "ios4_work"
    work.mkdir(parents=True, exist_ok=True)
    args.out.parent.mkdir(parents=True, exist_ok=True)

    print(f"[1/5] Obtaining decrypted rootfs HFS partition ({ROOTFS_DMG_NAME})...")
    if args.reuse_src:
        src_hfs = Path(args.reuse_src)
        if not src_hfs.is_file():
            raise SystemExit(f"--reuse-src not found: {src_hfs}")
        print(f"  reusing {src_hfs}")
    else:
        src_hfs = work / "src_rootfs.hfs"
        n31_dmg.decrypt_rootfs_from_ipsw(args.ipsw, ROOTFS_DMG_NAME, src_hfs,
                                         work / "dmg")

    stage = work / "stage"
    meta_file = stage / ".n31_meta.json"
    if args.restage or not meta_file.is_file():
        print("[2/5] Staging stock iOS 4.2.1 filesystem to NTFS...")
        shutil.rmtree(stage, ignore_errors=True)
        meta = n31_hfs.stage_from_hfs(src_hfs, stage)
    else:
        print("[2/5] Reusing staged tree (delete build/ios4_work/stage to force)")
        meta = json.loads(meta_file.read_text(encoding="utf-8"))

    print("[3/5] Applying N31 iOS 4.2.1 rootfs patches...")
    orig = _install_windows_metadata_shims(stage, meta)
    try:
        bluetool = ensure_bluetool(args.ld_wrapper)
        apply_n31_patches(stage, bluetool, patchram_hcd, args.keep_lockscreen)
        (stage / ".n31_meta.json").write_text(json.dumps(meta), encoding="utf-8")
    finally:
        os.chmod, os.symlink = orig

    print(f"[4/5] Building {args.size_mb} MiB case-sensitive HFS+ image -> {args.out}")
    n31_hfs.stage_to_hfs(stage, args.out, args.size_mb, meta=meta)

    print("[5/5] Fixing HFS+ catalog UIDs/GIDs (root/mobile)...")
    run([sys.executable, N31 / "tools/hfs_fix_owners.py", args.out])

    import n31_hfs as _h
    r = _h.HFSPlusReader(args.out)
    n_files = sum(1 for e in r.walk_all() if e[1] == "f")
    r.close()
    print(f"SUCCESS: Built N31 iOS 4.2.1 rootfs -> {args.out} "
          f"({args.out.stat().st_size // 1048576} MiB, {n_files} files)")
    if args.copy_to_ipod:
        copy_to_ipod_safe(args.out, Path("D:/ios4.img"))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--ipsw", type=Path,
                    default=default_ipsw_path(REPO, "iPod2,1_4.2.1_8C148_Restore.ipsw"),
                    help="Path to clean Apple iPod2,1_4.2.1_8C148_Restore.ipsw (auto-downloaded if missing)")
    ap.add_argument("--out", type=Path, default=BUILD / "n31_ios4_root.hfs",
                    help="Output raw Case-sensitive Journaled HFS+ image")
    ap.add_argument("--size-mb", type=int, default=1400,
                    help="Final HFS+ image size in MiB (default: 1400)")
    ap.add_argument("--ld-wrapper", type=Path,
                    default=N31 / "tools/ld_wrapper.sh",
                    help="Path to ld64 wrapper for compiling ARMv6 n31_bluetool")
    ap.add_argument("--skip-lockscreen", action="store_true", help="Set SBDontLockEver=true (also configurable in Settings -> Advanced)")
    ap.add_argument("--keep-lockscreen", action="store_true", default=True,
                    help="Keep stock lockscreen enabled instead of SBDontLockEver=true")
    ap.add_argument("--copy-to-ipod", action="store_true",
                    help="Also safely copy the built image to the iPod volume")
    ap.add_argument("--reuse-src", type=Path, default=None,
                    help="Windows: reuse an already-extracted src_rootfs.hfs (skips IPSW/DMG steps)")
    ap.add_argument("--restage", action="store_true",
                    help="Windows: force re-staging of the NTFS tree")
    args = ap.parse_args()

    args.ipsw = ensure_ipsw(args.ipsw, IPSW_URL)
    patchram_hcd = N31 / "firmware/bcm2076b1_patchram.hcd"
    if not patchram_hcd.exists():
        patchram_hcd = BUILD / "firmware/bcm2076b1_patchram.hcd"

    if IS_WINDOWS:
        build_windows(args, patchram_hcd)
        return

    vfdecrypt = ensure_vfdecrypt()
    bluetool = ensure_bluetool(args.ld_wrapper)

    args.out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="n31-ios4-rootfs-") as td_s:
        td = Path(td_s)
        enc_dmg = td / ROOTFS_DMG_NAME
        dec_dmg = td / "rootfs_dec.dmg"
        cdr_base = td / "rootfs_raw"
        cdr_img = td / "rootfs_raw.cdr"
        src_hfs = td / "src_rootfs.hfs"
        src_mnt = td / "mnt_src"
        dst_mnt = td / "mnt_dst"
        src_mnt.mkdir()
        dst_mnt.mkdir()

        print(f"[1/6] Extracting {ROOTFS_DMG_NAME} from {args.ipsw.name}...")
        with zipfile.ZipFile(args.ipsw, "r") as zf:
            zf.extract(ROOTFS_DMG_NAME, td)

        print("[2/6] Decrypting Apple iOS 4.2.1 rootfs DMG...")
        run([vfdecrypt, enc_dmg, dec_dmg, ROOTFS_VFDECRYPT_KEY])

        print(f"[3/6] Creating fresh {args.size_mb} MiB Case-sensitive HFS+ image ({args.out})...")
        with open(args.out, "wb") as f:
            f.truncate(args.size_mb * 1024 * 1024)

        dev_src = dev_dst = None
        try:
            out_src = subprocess.check_output(
                ["hdiutil", "attach", "-readonly", "-nobrowse", "-mountpoint", str(src_mnt), str(dec_dmg)],
                text=True,
            )
            dev_src = out_src.splitlines()[0].split()[0]

            dev_dst = attach_raw(args.out, readonly=False)
            run(["newfs_hfs", "-s", "-v", "N31iOS4", "-b", "4096", dev_dst])
            run(["diskutil", "mount", "-mountPoint", dst_mnt, dev_dst])

            print("  Copying stock iOS 4.2.1 filesystem via ditto...")
            skip = {".file", ".Trashes", ".fseventsd", ".Spotlight-V100", ".DS_Store"}
            for entry in sorted(src_mnt.iterdir()):
                if entry.name in skip or entry.name.startswith(".HFS+"):
                    continue
                if entry.is_symlink():
                    os.symlink(os.readlink(entry), dst_mnt / entry.name)
                else:
                    run(["ditto", "--noqtn", "--nohfsCompression", "--nopreserveHFSCompression", entry, dst_mnt / entry.name])

            apply_n31_patches(dst_mnt, bluetool, patchram_hcd, args.keep_lockscreen)

            run(["diskutil", "unmount", dst_mnt])
            run(["diskutil", "unmount", src_mnt])
            detach_dev(dev_src); dev_src = None
            detach_dev(dev_dst); dev_dst = None

            print("[5/6] Fixing HFS+ catalog UIDs/GIDs (root/mobile) & enabling journaling...")
            run([sys.executable, N31 / "tools/hfs_fix_owners.py", args.out])

            dev_dst = attach_raw(args.out, readonly=False)
            run(["fsck_hfs", "-fy", dev_dst])
            run(["diskutil", "mount", "-mountPoint", dst_mnt, dev_dst])
            run(["diskutil", "enableJournal", dst_mnt])
            run(["diskutil", "unmount", dst_mnt])
            run(["fsck_hfs", "-fn", dev_dst])
            detach_dev(dev_dst); dev_dst = None
        finally:
            if dev_src:
                subprocess.run(["diskutil", "unmount", "force", src_mnt], check=False, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                detach_dev(dev_src)
            if dev_dst:
                subprocess.run(["diskutil", "unmount", "force", dst_mnt], check=False, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                detach_dev(dev_dst)

    print(f"SUCCESS: Built clean reproducible N31 iOS 4.2.1 rootfs -> {args.out} ({args.out.stat().st_size // 1048576} MiB)")
    if args.copy_to_ipod:
        copy_to_ipod_safe(args.out, Path("/Volumes/iPod/ios4.img"))


if __name__ == "__main__":
    main()

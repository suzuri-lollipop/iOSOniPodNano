# AGENTS.md — iOSOniPodNano working notes (memory bank)

Durable facts for anyone (human or agent) continuing this port. Every claim below was
verified on real hardware or in this tree; items marked **TODO** are open questions.
Last updated: 2026-12-02 (Asia/Tokyo).

## Status

* Windows support: pure-Python HFS+/UDIF/vfdecrypt toolchain, `start.cmd`, macOS CI
  (`.github/workflows/macos-kernel.yml`) that builds the kernel and publishes the
  release tag `kernel-latest`.
* Upstream `1.0.1` is merged into `main` (`9bde076`). Its release notes matter here:
  CPU overclock is now opt-in (stock 342 MHz default) "to reduce kernel panics",
  NAND free bands are always erased before first write, and PPN 1.0 units fall back
  to RO+COW instead of persistent NAND writes.
* **The device boots iOS** — both `iOS 4.img` and `iOS 2.img` (official release images) —
  with kernel `xnu_ios.bin` = 4,710,212 bytes, sha256 `bf86a505fa311cc4…` (built by CI from
  `d75150e`, i.e. upstream 1.0.1 + our diagnostics). Before that it panicked in
  `exec of /sbin/launchd, errno 2` on every boot; the DIY image has not been retried since.
* Current objective: **runtime optimisation** (see "Optimisation map").

## Layout that matters

| Path | Why |
|---|---|
| `n31/Makefile` | `make -C n31 kernel bundle` is what CI runs; `bundle` publishes nothing, CI uploads |
| `n31/tools/n31_hfs.py` | pure-Python HFS+ writer/reader used on Windows (see its module docstring for byte offsets) |
| `n31/tools/deploy_to_ipod.py`, `boot_ios_nand.py` | macOS-side deploy/wave writer/manifest builder |
| `xnu/pexpert/arm/pe_s5l8740_n31.c` | boot splash, DRAM log, panic banner, clock setup, boot-arg parsing |
| `xnu/iokit/.../AppleARMPlatform/n31_nand.c` | NAND FTL: extents, page cache (`gPCache`), RW pool, erase policy |
| `xnu/iokit/.../AppleARMPlatform/N31BlockDev.cpp` | publishes the image as `IOS_MEDIA` (BSD root) |
| `xnu/bsd/hfs/hfs_vfsutils.c`, `hfs_vfsops.c` | volume-header validation, `hfs_mountfs`, our mount forensics |
| `xnu/bsd/kern/kern_exec.c` | `load_init_program` + init-exec forensics |
| `build/probe/*.py` | local probes (image inspection, deploy, frame extraction). `build/` is gitignored |

## Verified commands

```powershell
# build + publish (macOS CI, 4-8 min; queue starvation does happen)
git push fork main
# deploy the published kernel, refuse wrong build, verify hash, clean-eject D:
.venv\Scripts\python.exe build\probe\deploy_kernel.py
# stream the official image out of the release zip onto the device
.venv\Scripts\python.exe build\probe\deploy_official_image.py
# DIY image sanity: does the extents B-tree look openable?
.venv\Scripts\python.exe build\probe\test_extents_tree.py
# panic-screen OCR: high fps + crop, never 1 fps full frames
#   -vf "fps=8,crop=iw:ih*0.55:0:ih*0.12,scale=iw*1.6:-1"
```

`deploy_kernel.py` refuses unless the binary contains every marker in `MARKERS`
(`N31PANIC ni=`, `N31MSG `, `N31P1 root=`, `N31PANIC path=`, `N31PANIC mnt=`).
Add a marker there whenever you add a banner field, otherwise a stale asset deploys silently.

## Device / boot facts

* Official flow (README): put `xnu_ios.bin` and `iOS *.img` in `iOS/` at the top level of the
  iPod's disk, eject, then on the nano open **iOS**, pick the version, tap Boot. Upgrades must
  update **NanoApps, `xnu_ios.bin` and the images together** — NanoApps is a separate release
  (`nfzerox/NanoApps` → `NanoApps-disk.zip`) and restoring it is macOS-side; we avoid it.
* Boot args seen on screen: `RD=DISK0 SERIAL=3 DEBUG=0x144 IOS4=1 IOS_VER=4 N31_NATIVE=1
  N31_PRIMARY_565=1 N31_NAND_RW=1 N31_VERBOSE=1`. They come from the on-device app
  (Boot Settings), not from the kernel.
* Kernel args parsed in code (`PE_parse_boot_argn`): `n31_verbose`, `n31_bootlogo`,
  `n31_bootlogo_light`, `ios_ver`, `n31_debug`, `n31_cpu_mhz` (342 default, 532/684 opt-in),
  `n31_dvfs`, `n31_zram`, `n31_zram_mb`, `n31_usbmux`, `n31_nand_rw` (0=RO+COW, 1=RW, 2=self-test).
* The nano is `iPod2,1`, 64 MB RAM, S5L8740, ~16 GB flash. Device volume: FAT32, label
  `SUZURIのIPO`, `D:` on this PC. FAT32 max file = 4 GiB − 1, and `iOS 4.img` is
  4,293,918,720 bytes, so it just fits.
* The LCD renders the log **uppercased**; real paths are lowercase (`/SBIN/LAUNCHD` is `/sbin/launchd`).
* Windows cannot peek device memory: `nano_scsi` is macOS-only (`-framework IOKit`), SCSI
  passthrough fails with error 50 even elevated, pyusb gets `NotImplementedError`/`USBError(2|5)`.
  **A video of the static panic screen is the only readout**, so every diagnostic must reach the screen.
* After a panic the device holds the screen ~15 s, then reboots into nanoOS and `D:` reappears
  (sometimes only after replugging).

## How a boot is read (the on-device instrumentation)

`pe_s5l8740_n31.c` keeps a lock-free DRAM log (`N31_LOGBUF_PHYS`, 256 KiB, header
`{magic, wpos, data[]}`), draws the last ~44 lines × 38 chars on the panic splash, and persists
the tail to `0x095f0000` with the `NBLG1234\n[XNU-PANIC]\n` tag. Because the backtrace and the
KDP boilerplate push everything else off screen, `n31_panic_banner()` appends its own lines
**at panic time, after the backtrace**, so they land at the bottom:

```
N31PANIC ni=<errno> p=<8 probe errnos> fs=<rootfs|none> sz=<launchd size> mg=<first4|from>
N31PANIC vh=<sig>/<ver> attr=0x… lmv=0x… jib=n vols=<blocks> cat=<start>/<blocks>
N31PANIC mnt=<stage>,<errno> tried=<fstype>
N31PANIC path=<failing namei path>
N31MSG <panic() line re-emitted from the log>
```

Mount stages (`gN31MountStage`, defined in `hfs_vfsutils.c`, written in `vfs_subr.c` and
`hfs_vfsops.c`): 31 = `vfs_mountroot` calling this fstype, 40 = root mounted,
51 = `hfs_mountfs` failed, 60 = volume mount (`hfs_MountHFSPlusVolume`) failed,
61 = failure before the volume mount was reached. `gN31MountErr` carries the errno.

Recipe for a new field: define a global at file scope in the C file that owns it, `extern` it in
`n31_panic_banner()`, print it with `n31_log_putc/puts/putu/puti/putx` (no kprintf at panic time),
and add the marker to `deploy_kernel.py`.

## Lessons that cost hours

1. **`exec of /sbin/launchd failed, errno 2` was never about the image contents.** The banner
   said `FS=NONE` and all eight path probes returned ENOENT: `rootvp` was NULL, so the root
   volume had not been mounted and *every* absolute lookup failed. Fix the mount, then look at files.
2. Diagnostics must be **proved to be running** before their output is trusted: confirm the build
   string and `KERNEL UUID` on the panic screen, and hash-verify the deployed `xnu_ios.bin`.
3. Uptime on the panic screen is in **nanoseconds** (`3237654000` = 3.24 s, not 32 s). A 3 s
   `delay()` we had added showed up exactly in that number — a cheap way to prove which build ran.
4. Reading the screen from **1 fps frames misreads hex digits**. Use ≥8 fps, crop the text block,
   scale ~1.6× before OCR.
5. Two real writer bugs were found while chasing (1) and are fixed, but neither caused the panic:
   * catalog file records wrote the fork block count into `clumpSize` @96 instead of
     `totalBlocks` @100 (`9dbfa0a`, `build/probe/fix_fork_blocks.py` patched 16636/16637 records);
   * the **extents B-tree was a single header node** (`treeDepth=0 rootNode=0 firstLeaf=0`),
     which is not a tree `btOpen()` accepts. Now header + one empty leaf (`7904f25`),
     covered by `build/probe/test_extents_tree.py`. Apple's own image uses 1024 extents blocks.
6. `N31VH` on screen matched the on-disk volume header exactly (sig/ver/attr/lmv/vols/cat start),
   which proves the block layer serves block 0 and the catalog header correctly. Trust the
   kernel's own dump over local guesses about what the device "must" have.
7. Pre-1.0.1 kernels **forced the CPU to 684 MHz** (`Raise … to 684 MHz`, zero PLL re-lock).
   Upstream made it opt-in because it panics some units; if a panic is flaky, retest at stock
   342 MHz before believing any software theory.
8. Upstream also fixed **stale NAND data**: bands were reused without erase ("never trust stale
   pre-erased markers across uncheckpointed resets"). Persistent RW means an earlier boot's
   writes can shadow the file you just copied — a changed image can look like it had no effect.
9. Do not conclude "no LC_LOAD_DYLINKER" from a hand-picked constant; `0x80000028` was bogus.
   The banner's `path=` field is what settles which lookup returned ENOENT.
10. `apply_patch` with a `*/` context line matched the licence header instead of the function and
    duplicated a signature; use a rarer context anchor. Individual `kern/*.h` headers are not
    exported — `#include <kern/misc_protos.h>` breaks the CI build.

## Optimisation map (current objective)

Measured facts first (all read from the code on 2026-12-02):

* **The panel is MIPI-DSI command mode**: every frame is a full 240×432 push
  (`n31_lcd_present_fmt()`), and the bridge is held for ~18 ms while it scans out.
  That caps the visible frame rate near 55 fps *and* the inter-frame wait is a CPU
  `nop` spin (`n31_lcd_wait_idle()`, and the head of `n31_lcd_present_fmt()`), so
  the CPU burns a whole scanout per frame. `n31_lcd_remaining_us()` already exists
  to sleep instead of spin, and the loop breaks early at 15.5 ms when the bridge
  reports idle — the 18 ms hold is the first real FPS target.
* **DVFS exists but is unreachable**: `n31_dvfs` gates `gN31CpuBoostCapable`, and the
  app never sends that argument (see the boot-arg list below), so boost/idle scaling
  is dead unless the kernel defaults it on for overclock configs — which upstream
  deliberately avoided ("keep steady 684 MHz to avoid runtime divider-switch glitches").
  Note `n31_cpu_set_boost()` hardcodes the reported 684/342 pair.
* **zram is already on**: `n31_zpager.c` defaults `n31_zram=1` with a 12 MiB LZ4 slab
  cap (`n31_zram_mb` is clamped to 12), so iOS 4+ memory pressure is already mitigated.
* **NAND page cache is 32 entries** (`NAND_PCACHE_SLOTS`), each a page row; raising it
  is cheap RAM but must be measured, not assumed.
* Boot args are built by NanoApps `apps/ios/ios.c: patch_xbot_bundle()` and
  `rd=disk0 serial=3 debug=0x144` are **hardcoded**, so verbose/serial cost cannot be
  turned off from the device UI. Keep a copy of that file via
  `build/probe/fetch_ios_c.py` (it saves `build/probe/NanoApps_ios.c`).

Instrument: `build/probe/fps_probe.py <clip.mp4>` turns a phone video of a repeated
gesture into effective FPS, animation duty cycle, dead gaps and a per-0.5 s sparkline
(auto-detects the LCD box; `--crop w,h` to pin it). Compare two clips of the *same*
action; handheld noise floor is ~2/255, threshold auto ≈8.

### Runtime CPU control from Settings ▸ Advanced (added `6390563`)

`kern.n31_cpu` is a string sysctl: reading returns `mhz=342 dvfs=0 high=1`, writing
`"532"` or `"dvfs=1"` applies it **while iOS runs** — no reboot per sample. It is
`CTLFLAG_ANYBODY` so SpringBoard can write it. `n31_ui_tweak.c` puts a **CPU Speed**
child pane (342/532/684, checkmark read back from the kernel) and an **Auto DVFS**
switch at the top of the existing Advanced pane.

* `n31_cpu_set_target()` normalises to the *pristine* stock CLKCON registers, captured
  at boot into `gN31StockCon/Div/Pll/1c` before anything writes them — the encoding is
  never guessed. It slows the buses, parks the CPU on PLL-B/2 and the DRAM/NAND divider
  (CLKCON+0x1c[31:16]) on PLL-B/3, re-locks PLL-A, and only then replays the proven
  boot-time sequence, so any target is reachable from any state.
* Auto DVFS can only be armed above stock: the governor needs the divider pair that only
  the overclock path sets up. Boot-time `n31_dvfs` stays opt-in, as upstream left it.
* `n31_cpu_set_boost()` no longer reports a hardcoded 684/342 pair, so the status line is
  truthful at 532 MHz (`gN31CpuHighMhz`).
* Deploying the tweak: the dylib lives *inside* the image (`/usr/lib/libn31ui.dylib`,
  injected via the rootfs builders' `dyld_libs`), so CI's `libn31ui.dylib` asset is
  written over the file's own blocks in place — `build/probe/patch_image_dylib.py`
  (`--image "D:/iOS/iOS 4.img"`, `--restore`, `--dry-run`). It pads to the original
  logical size, so no HFS+ record changes. `build/probe/list_img.py` shows catalog
  entries (`kind` is `f`/`d`/`l`, paths carry no leading slash).
  Turn Boot Settings ▸ Persistent Storage OFF first, otherwise the NAND COW pool can keep
  serving the old blocks; if the new rows never appear, suspect journal replay.

Already done: the `delay(1000000)` in the `N31VH` one-shot dump is gone (it cost up to 2 s of
boot for a readout the panic banner now carries for free). Everything else in the diagnostics
is panic-time only (`n31_init_forensics`, `n31_panic_banner`); the two `N31VH:` printfs and the
mount-stage stores are still worth gating behind `n31_debug`.

Open actions, in the order worth trying:

1. **A/B the CPU clock** (no code needed): Boot Settings ▸ CPU Overclock, same gesture,
   two clips, `fps_probe.py` compares them. 532 MHz first — this unit ran 684 MHz fixed
   for weeks while something else was broken, so 684 is a second step, not the first.
2. **Cut the per-frame spin** in the DSI path: release the bridge as soon as the panel
   reports idle (the 15.5 ms break already exists) instead of holding 18 ms, and let the
   caller sleep on `n31_lcd_remaining_us()` rather than spin. Measure before and after.
3. **NAND page cache**: try `NAND_PCACHE_SLOTS` 32 → 64 (≈ +0.25 MiB) and A/B app launch.
4. **`serial=3 debug=0x144` are hardcoded by the app**; if the serial console is costing
   runtime prints, neutralising it has to happen kernel-side (gate UART writes on
   `n31_verbose`), not in the app.
5. **Mount cost** (boot time, not FPS): official images are journaled
   (`attr=0x80002100`, `jib=248812`, `lmv="HFSJ"`), so replay runs after an unclean
   unmount; DIY images are non-journaled. `n31_nand_rw=0` is a cheap fast baseline.
6. App-side UI settings that change per-frame work: Settings ▸ Zoom mode,
   Settings ▸ Advanced ▸ Skip Lock.

## Rules of engagement (this workspace)

* Push only to remote `fork` (`suzuri-lollipop/iOSOniPodNano`); `origin` is `nfzerox` and pushes 403
  (public reads via `gh api` work). `gh` lives at `C:\home\suzuri\bin\bin\gh.exe`.
* The human does every physical boot (Home+Power 8–10 s) and videos the screen; verbose boot is
  on with boot-arg `N31_VERBOSE=1`. Ask for a video of the **static** screen, held ~15 s.
* Do not put an iOS payload into auto-launch until the thing being launched is proven to boot.
* Python: use `.venv\Scripts\python.exe`; ffmpeg is at
  `.venv\Lib\site-packages\imageio_ffmpeg\binaries\ffmpeg-win-x86_64-v9.0.2.exe`.
  Write a `.py` file instead of inline PowerShell-Python (quoting will bite).
* Session policy: danger-full-access, approval prompts disabled — **never** pass `sandbox_permissions`.
* Reply to the user in Japanese; keep code, comments and this file in English.

## TODO / open questions

* Baseline FPS clips at 342 / 532 MHz are not recorded yet — see action 1 above.
* Does the DIY image boot now that the extents B-tree is valid? Rebuild it with
  `n31/tools/n31_hfs.py` and retry — the mount-stage banner will name the layer if it still fails.
* NanoApps on the device predates 1.0.1; it works, but a NanoApps update is required by the
  README for a fully official stack and is macOS-side.
* The Apple-logo "stuck" recovery (`./start unbrick`, `n31/tools/unbrick_nano.py`) needs macOS —
  we have no recovery path on Windows, so avoid experiments that can brick the nanoOS side.
* Deferred feature request: a NanoApps toggle to save the boot log to a file
  (`ios.c` `s_want_logfile`, `settings.cfg l=`, kernel writes the DRAM log at `0x095f0000`).

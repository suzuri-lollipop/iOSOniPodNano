# Linux host port of the iOS-on-iPod-nano kernel build

Goal: build `mach_kernel` (TARGET_CONFIGS="DEVELOPMENT ARM S5L8740_N31") on a
Linux host, inside Docker (host has no sudo).

## Build graph (from n31/Makefile `kernel` target)

1. `n31/tools/build_ld64.sh` -> builds `arm-apple-darwin11-ld` from
   tpoechtrager/cctools-port @ ef969083. Cross-builds fine on Linux.
2. `make -C xnu ...` (MakeInc.cmd already has a `UNAME_S==Linux` branch,
   but it resolves every tool via `/usr/bin/xcrun` -> we provide an xcrun shim).
3. Host tools built by the XNU build itself (SETUP): `decomment`, `md`,
   (`config`); `kextsymboltool`/`setsegname` are Darwin-only in SETUP/Makefile
   but their .c files are in-tree and may compile on Linux.

## Tool mapping (xcrun shim -> /usr/local/apple-bin)

| xcrun -find   | provider                                             |
|---------------|------------------------------------------------------|
| clang/clang++ | apt clang, wrapped to rewrite `-arch armvN` -> `-target armvN-apple-ios4.0` (+`-mthumb` for v7) |
| ld            | n31/tools/ld_wrapper.sh -> cctools ld64               |
| as            | apple-bin/as: `clang -cc1as -filetype obj` wrapper    |
| strip,nm,lipo,nmedit,libtool | cctools-port builds                |
| mig           | markmentovai/bootstrap_cmds (cross_platform branch)   |
| unifdef       | FreeBSD unifdef.c (single file, trivial)              |
| setsegname    | xnu/SETUP/setsegname/setsegname.c built on Linux      |
| kextsymboltool| xnu/SETUP/kextsymboltool/kextsymboltool.c on Linux    |

## cc_kext replacement

macOS links `libclang_rt.cc_kext.a` (stripped libc++/abi for kexts).
Strategy: link, harvest undefined symbols, build minimal `n31_cc_kext.a`
with pure-virtual/guard/terminate handlers (XNU libkern provides its own
operator new/delete). Override `CLANG_RT` env var in n31/Makefile.

## Known host-assumption issues to patch (minimal diffs)

- n31/Makefile: `NCPU := $(shell sysctl -n hw.ncpu)` -> fallback to nproc
  (otherwise `-j` is unbounded).
- `-fapple-kext` in CXXFLAGS_GEN: verify clang 18 accepts it; else override
  CXXFLAGS_GEN from the command line.
- HOST_CC on Linux is gcc-15 via `cc`; n31 already passes forgiving flags.

## Layout

- `build/` (repo-local, gitignored): all artifacts (shared with macOS flow)
  - `build/cctools-port` source, `build/ld64` prefix
  - `build/apple-bin` xcrun-shim tool dir (aka /usr/local/apple-bin in image)
  - `build/xnu-obj|xnu-sym|xnu-dst` as on macOS
- Container: `linux-port/Dockerfile`, run as host uid; `linux-port/build.sh`
  drives everything inside.

## Usage

```sh
bash linux-port/build.sh              # build image on first run, then kernel
REBUILD_IMAGE=1 bash linux-port/build.sh   # force image rebuild (Dockerfile/apple-bin changed)
```

Exit code 2 means the cc_kext harvest extended the archive — just rerun.
Result: `build/xnu-obj/DEVELOPMENT_ARM_S5L8740_N31/mach_kernel` (armv7 Mach-O).

## Gotchas learned the hard way

- BuildKit breaks on the host (`read-only file system`): build with
  `DOCKER_BUILDKIT=0` and `--network=host` (build.sh does this).
- `/usr/bin/xcrun` shim must print exactly one absolute path and exit 0.
- `as`: clang driver runs `as -Q -arch armv7 -o out in.s` when a TU is
  compiled with `-no-integrated-as`. Our shim is
  `clang -cc1as -triple armv7-apple-ios4.0 -filetype obj ...` — this clang
  build rejects `-filetype=obj` (needs the space form) and without filetype
  it silently emits assembly TEXT, poisoning .o files.
- XNU mixes CFLAGS into C++ compiles (P_RULE_1A passes CFLAGS to KC++), so
  `-std=gnuNN` must NOT go into OTHER_CFLAGS.
- clang >= 16 emits `_memcpy.NN`-suffixed references for out-of-line inline
  memcpy fallbacks; cc_kext trampoline stubs (mk_cc_kext.sh) alias them to
  the kernel's real memcpy/memset. `-fno-unique-internal-linkage-names`
  alone did not remove them.
- `__cxa_pure_virtual` is provided by libkern/OSRuntime.cpp — cc_kext must
  not stub it (ld64 duplicate symbol).
- `-no-integrated-as` + tcsh `doconf` + root-owned objects (purge caches via
  `docker run ... find -delete`), and top-level `make` returns 0 even when a
  sub-make fails (build-inside.sh gates on mach_kernel existence).

## Status log

- [x] analysis complete (this file)
- [x] docker image builds (ubuntu 26.04 + clang 21 + cctools-port ld64 + bootstrap_cmds mig)
- [x] cctools ld64 + tools (arm-apple-darwin11-ld via /opt/ld64)
- [x] mig builds (markmentovai/bootstrap_cmds @ cross_platform)
- [x] first mach_kernel link attempt -> SUCCESS
      mach_kernel 5.9MB / mach_kernel.sys 7.9MB, Mach-O armv7 NOUNDEFS
      (DEVELOPMENT ARM S5L8740_N31, ~25k symbols)


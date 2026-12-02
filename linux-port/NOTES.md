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
| as            | clang -c wrapper (integrated asm)                     |
| strip,nm,lipo,nmedit,libtool | cctools-port builds                |
| mig           | opensource-apple/mig or darling-mig (built on Linux)  |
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

## Status log

- [x] analysis complete (this file)
- [ ] docker image builds
- [ ] cctools ld64 + tools
- [ ] mig builds
- [ ] first mach_kernel link attempt

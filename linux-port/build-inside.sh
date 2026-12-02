#!/bin/bash
# In-container kernel build orchestrator for the Linux XNU port.
# Mounted repo at /work; artifacts persisted under /work/build/.
set -uo pipefail

REPO=/work
BUILD=$REPO/build
TOOLS=/opt/apple-tools/bin
JOBS=$(nproc)
CCKEXT=$BUILD/lib/libclang_rt.cc_kext.a

mkdir -p "$BUILD/xnu-obj" "$BUILD/xnu-sym" "$BUILD/dst" "$BUILD/lib" "$BUILD/ld64/bin"
export N31_LD_BIN=${N31_LD_BIN:-/opt/ld64/bin/arm-apple-darwin11-ld}
export N31_LD_MODE=direct

# ---- 1. SETUP host tools that XNU only builds on Darwin --------------------
if [ ! -x "$TOOLS/setsegname" ]; then
    echo "=== building setsegname ==="
    clang -O2 -w -Dboolean_t=int -I"$TOOLS/../include" \
        "$REPO/xnu/SETUP/setsegname/setsegname.c" -o "$TOOLS/setsegname" \
        || { echo "setsegname build FAILED"; exit 1; }
fi
if [ ! -x "$TOOLS/kextsymboltool" ]; then
    echo "=== building kextsymboltool ==="
    clang -O2 -w -I"$TOOLS/../include" \
        "$REPO/xnu/SETUP/kextsymboltool/kextsymboltool.c" \
        -o "$TOOLS/kextsymboltool" \
        /opt/cctools/lib/libarchitecture.a -luuid \
        || { echo "kextsymboltool build FAILED"; exit 1; }
fi
cp -f "$TOOLS/setsegname" "$TOOLS/kextsymboltool" "$BUILD/" 2>/dev/null || true

# ---- 2. cc_kext replacement (seed on first run, harvest-extend later) ------
HARVEST=0
if [ ! -f "$CCKEXT" ]; then
    echo "=== seeding libclang_rt.cc_kext.a ==="
    "$REPO/linux-port/mk_cc_kext.sh" "$CCKEXT" || { echo "cc_kext seed FAILED"; exit 1; }
fi

HOST_CC='clang -std=gnu89 -w'

make -C "$REPO/xnu" \
    -j"$JOBS" \
    OBJROOT="$BUILD/xnu-obj" SYMROOT="$BUILD/xnu-sym" DSTROOT="$BUILD/dst" \
    SDKROOT=/ SDKROOT_RESOLVED=/ PLATFORM=MacOSX SDKVERSION=14.0 \
    TAR=/usr/bin/tar PERL=/usr/bin/perl NO_DTRACE_SYMS=YES \
    CC=/opt/apple-tools/bin/clang-shim CXX=/opt/apple-tools/bin/clang++-shim \
    RC_LDFLAGS="-fuse-ld=$REPO/n31/tools/ld_wrapper.sh" \
    LD="$REPO/n31/tools/ld_wrapper.sh" \
    LD_KERNEL_LIBS="$CCKEXT" \
    HOST_CC="$HOST_CC" \
    DEPLOYMENT_TARGET_FLAGS="-miphoneos-version-min=6.0" \
    OTHER_CFLAGS="-w -Qunused-arguments" \
    OTHER_CXXFLAGS="-std=gnu++98 -w -Qunused-arguments -fapple-kext" \
    TARGET_CONFIGS="DEVELOPMENT ARM S5L8740_N31" \
    all 2>&1 | tee "$BUILD/build-pass.log"

RC=${PIPESTATUS[0]}
KOUT=$BUILD/xnu-obj/DEVELOPMENT_ARM_S5L8740_N31

if [ "$RC" = 0 ]; then
    echo "=== BUILD OK ==="
    ls -l "$KOUT/mach_kernel" "$KOUT/mach_kernel.sys" 2>/dev/null
    exit 0
fi

if grep -q 'Undefined symbols' "$BUILD/build-pass.log"; then
    echo "=== cc_kext harvest: extending $CCKEXT ==="
    rm -f "$CCKEXT"
    "$REPO/linux-port/mk_cc_kext.sh" "$CCKEXT" "$BUILD/build-pass.log" \
        || { echo "cc_kext harvest FAILED"; exit 1; }
    echo "=== rerun: bash linux-port/build-inside.sh ==="
    exit 2
fi

echo "=== build failed (rc=$RC); tail of log ==="
tail -40 "$BUILD/build-pass.log"
exit "$RC"

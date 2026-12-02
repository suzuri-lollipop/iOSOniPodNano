#!/bin/bash
# Runs at docker-build time. Produces /opt/apple-tools with:
#  - ld64 (cctools-port @ project PIN) -> /opt/ld64/bin/arm-apple-darwin11-ld
#  - cctools host tools (strip, lipo, nm, nmedit, size, libtool, otool)
#  - mig (markmentovai/bootstrap_cmds, cross_platform branch)
set -euo pipefail

PIN=ef969083aecf77dee1814d6961a06b88af23edef
PREFIX=/opt/apple-tools
SRC=/opt
JOBS=$(nproc)
mkdir -p "$PREFIX" /opt/src

# ---- dispatch shim -----------------------------------------------------------
# cctools-port hard-requires libdispatch (dispatch_once etc.); Ubuntu has no
# libdispatch-dev. linux-port/dispatch-shim is a serial pthread implementation
# of the tiny API surface ld64/vtool actually use. Install into /usr/local so
# configure's build==host -isystem/-L flags pick it up; link as static .a so
# ld64 has no runtime dependency.
mkdir -p /usr/local/include /usr/local/lib
cp -a "$SRC/dispatch-shim/dispatch" /usr/local/include/
clang -fblocks -O2 -Wall -I/usr/local/include \
    -c "$SRC/dispatch-shim/dispatch.c" -o /tmp/dispatch.o
rm -f /usr/local/lib/libdispatch.a
ar rcs /usr/local/lib/libdispatch.a /tmp/dispatch.o

git init -q /opt/src/cctools-port
cd /opt/src/cctools-port
git remote add origin https://github.com/tpoechtrager/cctools-port
git fetch --depth 1 -q origin "$PIN"
git checkout -q FETCH_HEAD

# configure lives in the cctools/ subdirectory (same as n31/tools/build_ld64.sh)
cd cctools
export PKG_CONFIG_PATH=/usr/local/lib/pkgconfig:${PKG_CONFIG_PATH:-}
# clang 21 turns several new warnings into errors under cctools' -Werror;
# demote all warnings back to warnings.
./configure --target=arm-apple-darwin11 --prefix="$PREFIX" \
    --with-libdispatch=/usr/local \
    CFLAGS="-g -O2 -Wno-error" CXXFLAGS="-g -O2 -Wno-error" \
    --disable-tapi --disable-lto-support > /tmp/cfg.log 2>&1 || { tail -40 /tmp/cfg.log; exit 1; }

make -j"$JOBS" > /tmp/ld64.log 2>&1 || { tail -80 /tmp/ld64.log; exit 1; }
make install >> /tmp/ld64.log 2>&1 || true

# ld64 install target varies; make sure the binary exists at the canonical path
LD_BIN="$PREFIX/bin/arm-apple-darwin11-ld"
if [ ! -x "$LD_BIN" ]; then
    LD_BIN=$(find "$PREFIX/bin" \( -name '*-ld' -o -name 'ld' \) | head -1)
fi
if [ -z "${LD_BIN:-}" ] || [ ! -x "$LD_BIN" ]; then
    echo "ld64 install produced nothing, checking build dir"; find /opt/src/cctools-port -name 'ld' -type f | head
    exit 1
fi
mkdir -p /opt/ld64/bin
cp -f "$LD_BIN" /opt/ld64/bin/arm-apple-darwin11-ld

# normalize tool names (cctools installs unprefixed or prefixed depending on version)
cd "$PREFIX/bin"
for t in strip nm nmedit lipo size libtool otool pagestuff segedit seg_hack; do
    real=$(ls -1 | grep -E "(^|-)$t\$" | head -1 || true)
    if [ -n "$real" ] && [ "$real" != "$t" ]; then ln -sf "$real" "$t"; fi
done

# pristine copy of cctools binaries (wrappers layered on top by the image may
# overwrite names in $PREFIX/bin; wrappers exec the pristine copies by path)
mkdir -p /opt/cctools/bin /opt/cctools/lib
cp -a "$PREFIX/bin/." /opt/cctools/bin/
ARCH_LIB=$(find /opt/src/cctools-port "$PREFIX" -name 'libarchitecture*.a' 2>/dev/null | head -1)
if [ -n "$ARCH_LIB" ]; then cp -f "$ARCH_LIB" /opt/cctools/lib/; fi

# mach-o host headers for building XNU SETUP tools (setsegname, kextsymboltool)
# Only mach-o/ comes from cctools; the small Darwin-only stub headers are
# written by build-inside.sh so they can be iterated without image rebuilds.
mkdir -p "$PREFIX/include"
INC=$(find /opt/src/cctools-port -type d -path '*/include/mach-o' | head -1)
if [ -n "$INC" ]; then
    mkdir -p "$PREFIX/include/mach-o"
    cp -a "$INC/." "$PREFIX/include/mach-o/"
fi
ls -la "$PREFIX/bin" "$PREFIX/include"

# ---- mig (Mach Interface Generator) -----------------------------------------
# opensource-apple has no standalone mig repo; bootstrap_cmds carries MIG and is
# patched to build cross-platform (autotools + flex/bison) on Linux.
git clone -q --depth 1 -b cross_platform \
    https://github.com/markmentovai/bootstrap_cmds /opt/src/mig
cd /opt/src/mig
autoreconf -i > /tmp/mig.log 2>&1 || { tail -40 /tmp/mig.log; exit 1; }
./configure --prefix="$PREFIX" >> /tmp/mig.log 2>&1 || { tail -40 /tmp/mig.log; exit 1; }
make -j"$JOBS" >> /tmp/mig.log 2>&1 || { tail -80 /tmp/mig.log; exit 1; }
make install >> /tmp/mig.log 2>&1
# bootstrap_cmds installs mig.sh -> mig; ensure the driver is on PATH
ls -la "$PREFIX/bin"/mig* 
"$PREFIX/bin/mig" 2>&1 | head -3 || true
echo "BUILD-TOOLS OK"

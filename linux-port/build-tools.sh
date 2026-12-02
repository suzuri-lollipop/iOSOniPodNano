#!/bin/bash
# Runs at docker-build time. Produces /opt/apple-tools with:
#  - ld64 (cctools-port @ project PIN) -> /opt/ld64/bin/arm-apple-darwin11-ld
#  - cctools host tools (strip, lipo, nm, nmedit, size, libtool, otool)
#  - mig (opensource-apple/mig)
set -euo pipefail

PIN=ef969083aecf77dee1814d6961a06b88af23edef
PREFIX=/opt/apple-tools
JOBS=$(nproc)
mkdir -p "$PREFIX" /opt/src

# ---- cctools-port (ld64 + binutils) ----------------------------------------
# cctools-port needs apple-libdispatch (provides dispatch_once + BlocksRuntime)
git clone -q --depth 1 https://github.com/tpoechtrager/apple-libdispatch /opt/src/libdispatch
cd /opt/src/libdispatch
make -j"$JOBS" > /tmp/dispatch.log 2>&1 || { tail -60 /tmp/dispatch.log; exit 1; }
make install >> /tmp/dispatch.log 2>&1 || { tail -20 /tmp/dispatch.log; exit 1; }

git init -q /opt/src/cctools-port
cd /opt/src/cctools-port
git remote add origin https://github.com/tpoechtrager/cctools-port
git fetch --depth 1 -q origin "$PIN"
git checkout -q FETCH_HEAD

# configure lives in the cctools/ subdirectory (same as n31/tools/build_ld64.sh)
cd cctools
export PKG_CONFIG_PATH=/usr/local/lib/pkgconfig:$PKG_CONFIG_PATH
./configure --target=arm-apple-darwin11 --prefix="$PREFIX" \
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
mkdir -p "$PREFIX/include"
INC=$(find /opt/src/cctools-port -type d -path '*/include/mach-o' | head -1)
if [ -n "$INC" ]; then
    mkdir -p "$PREFIX/include/mach-o"
    cp -a "$INC/." "$PREFIX/include/mach-o/"
fi
if [ ! -f "$PREFIX/include/mach/machine.h" ]; then
    mkdir -p "$PREFIX/include/mach"
    cat > "$PREFIX/include/mach/machine.h" <<'EOF'
#ifndef _MACH_MACHINE_H
#define _MACH_MACHINE_H
enum NXByteOrder { NX_UnknownByteOrder, NX_LittleEndian, NX_BigEndian };
# define NXUnknownByteOrder NX_UnknownByteOrder
# define NXLittleEndian     NX_LittleEndian
# define NXBigEndian        NX_BigEndian
#endif
EOF
fi
ls -la "$PREFIX/bin" "$PREFIX/include"

# ---- mig --------------------------------------------------------------------
git clone -q --depth 1 https://github.com/opensource-apple/mig /opt/src/mig
cd /opt/src/mig
if [ -f autogen.sh ]; then ./autogen.sh > /tmp/mig.log 2>&1
elif [ ! -f configure ]; then autoreconf -i > /tmp/mig.log 2>&1
fi
./configure --prefix="$PREFIX" >> /tmp/mig.log 2>&1 || { tail -40 /tmp/mig.log; exit 1; }
make -j"$JOBS" >> /tmp/mig.log 2>&1 || { tail -80 /tmp/mig.log; exit 1; }
make install >> /tmp/mig.log 2>&1
/opt/apple-tools/bin/mig 2>&1 | head -3 || true
echo "BUILD-TOOLS OK"

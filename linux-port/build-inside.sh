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
# Darwin-only stub headers for the SETUP tools (mach-o/ itself ships from the
# image's /opt/apple-tools/include). Regenerated each run: edit here, rerun.
STUB=$TOOLS/../include
mkdir -p "$STUB/mach" "$STUB/architecture"
cat > "$STUB/Availability.h" <<'EOF'
#ifndef _AVAILABILITY_H
#define _AVAILABILITY_H
#endif
EOF
cat > "$STUB/libc.h" <<'EOF'
#ifndef _LIBC_H_STUB
#define _LIBC_H_STUB
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mman.h>
typedef uintptr_t vm_offset_t;
typedef size_t    vm_size_t;
#endif
EOF
cat > "$STUB/linux_compat.h" <<'EOF'
#ifndef _LINUX_COMPAT_H
#define _LINUX_COMPAT_H
#include <stdint.h>
#include <stddef.h>
#ifndef boolean_t
typedef int boolean_t;
#endif
#ifndef TRUE
#define TRUE  1
#define FALSE 0
#endif
typedef uintptr_t vm_offset_t;
typedef size_t    vm_size_t;
#endif
EOF
mkdir -p "$STUB/libkern"
cat > "$STUB/libkern/OSByteOrder.h" <<'EOF'
#ifndef _LIBKERN_OSBYTEORDER_H
#define _LIBKERN_OSBYTEORDER_H
#include <stdint.h>
#define OSSwapConstInt16(x) __builtin_bswap16(x)
#define OSSwapConstInt32(x) __builtin_bswap32(x)
#define OSSwapConstInt64(x) __builtin_bswap64(x)
#define OSSwapInt16 OSSwapConstInt16
#define OSSwapInt32 OSSwapConstInt32
#define OSSwapInt64 OSSwapConstInt64
#define OSSwapBigToHostInt16(x) (x)
#define OSSwapBigToHostInt32(x) (x)
#define OSSwapBigToHostInt64(x) (x)
#define OSSwapHostToBigInt16(x) (x)
#define OSSwapHostToBigInt32(x) (x)
#define OSSwapHostToBigInt64(x) (x)
#define OSSwapLittleToHostInt16 OSSwapConstInt16
#define OSSwapLittleToHostInt32 OSSwapConstInt32
#define OSSwapLittleToHostInt64 OSSwapConstInt64
#define OSSwapHostToLittleInt16 OSSwapConstInt16
#define OSSwapHostToLittleInt32 OSSwapConstInt32
#define OSSwapHostToLittleInt64 OSSwapConstInt64
#endif
EOF
cat > "$STUB/mach/machine.h" <<'EOF'
#ifndef _MACH_MACHINE_H
#define _MACH_MACHINE_H
typedef int cpu_type_t;
typedef int cpu_subtype_t;
#define CPU_ARCH_ABI64      0x01000000
#define CPU_TYPE_X86        ((cpu_type_t)7)
#define CPU_TYPE_X86_64     (CPU_TYPE_X86 | CPU_ARCH_ABI64)
#define CPU_TYPE_ARM        ((cpu_type_t)12)
#define CPU_TYPE_ARM64      (CPU_TYPE_ARM | CPU_ARCH_ABI64)
#define CPU_TYPE_POWERPC    ((cpu_type_t)18)
#define CPU_TYPE_POWERPC64  (CPU_TYPE_POWERPC | CPU_ARCH_ABI64)
#define CPU_TYPE_I386       ((cpu_type_t)7)
#define CPU_SUBTYPE_ARM_V7  ((cpu_subtype_t)9)
#define CPU_SUBTYPE_ARM_V7S ((cpu_subtype_t)11)
#define CPU_SUBTYPE_ARM_V7K ((cpu_subtype_t)12)
#endif
EOF
cat > "$STUB/architecture/byte_order.h" <<'EOF'
#ifndef _ARCHITECTURE_BYTE_ORDER_H
#define _ARCHITECTURE_BYTE_ORDER_H
#include <stdint.h>
#include <string.h>
enum NXByteOrder { NX_UnknownByteOrder, NX_LittleEndian, NX_BigEndian };
#define NXUnknownByteOrder NX_UnknownByteOrder
#define NXLittleEndian     NX_LittleEndian
#define NXBigEndian        NX_BigEndian
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
#define NXHostByteOrder() NX_BigEndian
#else
#define NXHostByteOrder() NX_LittleEndian
#endif
#define NXSwapShort(x)  __builtin_bswap16(x)
#define NXSwapInt(x)    __builtin_bswap32(x)
#define NXSwapLong(x)   __builtin_bswap64(x)
static __inline__ float NXSwapFloat(float v){ uint32_t u; memcpy(&u,&v,4); u=__builtin_bswap32(u); float r; memcpy(&r,&u,4); return r; }
static __inline__ double NXSwapDouble(double v){ uint64_t u; memcpy(&u,&v,8); u=__builtin_bswap64(u); double r; memcpy(&r,&u,8); return r; }
#define NXSwapLittleShortToHost(x) ((unsigned short)NXSwapShort(x))
#define NXSwapLittleIntToHost(x)   ((unsigned int)NXSwapInt(x))
#define NXSwapLittleLongToHost(x)  ((unsigned long long)NXSwapLong(x))
#define NXSwapHostShortToLittle(x) ((unsigned short)NXSwapShort(x))
#define NXSwapHostIntToLittle(x)   ((unsigned int)NXSwapInt(x))
#define NXSwapHostLongToLittle(x)  ((unsigned long long)NXSwapLong(x))
#define NXSwapBigShortToHost(x)  ((unsigned short)(x))
#define NXSwapBigIntToHost(x)    ((unsigned int)(x))
#define NXSwapBigLongToHost(x)   ((unsigned long long)(x))
#define NXSwapHostShortToBig(x)  ((unsigned short)(x))
#define NXSwapHostIntToBig(x)    ((unsigned int)(x))
#define NXSwapHostLongToBig(x)   ((unsigned long long)(x))
#endif
EOF

if [ ! -x "$TOOLS/setsegname" ]; then
    echo "=== building setsegname ==="
    clang -O2 -w -Dboolean_t=int -I"$TOOLS/../include" \
        -include "$TOOLS/../include/linux_compat.h" \
        "$REPO/xnu/SETUP/setsegname/setsegname.c" -o "$TOOLS/setsegname" \
        || { echo "setsegname build FAILED"; exit 1; }
fi
if [ ! -x "$TOOLS/kextsymboltool" ]; then
    echo "=== building kextsymboltool ==="
    SWAPC=$(find /opt/src/cctools-port -path '*libmacho/swap.c' | head -1)
    [ -n "$SWAPC" ] || { echo "libmacho/swap.c not found"; exit 1; }
    cat > /tmp/kst_arch_stub.c <<'EOF'
#include <string.h>
#include <mach-o/arch.h>

static const NXArchInfo g_all[] = {
    {"i386",    CPU_TYPE_I386,   (cpu_subtype_t)-1,   NX_LittleEndian, "Intel i386"},
    {"x86_64",  CPU_TYPE_X86_64, (cpu_subtype_t)3,    NX_LittleEndian, "Intel x86_64"},
    {"armv6",   CPU_TYPE_ARM,    (cpu_subtype_t)6,    NX_LittleEndian, "ARM v6"},
    {"armv7",   CPU_TYPE_ARM,    CPU_SUBTYPE_ARM_V7,  NX_LittleEndian, "ARM v7"},
    {"armv7s",  CPU_TYPE_ARM,    CPU_SUBTYPE_ARM_V7S, NX_LittleEndian, "ARM v7s"},
    {"armv7k",  CPU_TYPE_ARM,    CPU_SUBTYPE_ARM_V7K, NX_LittleEndian, "ARM v7k"},
    {"arm64",   CPU_TYPE_ARM64,  (cpu_subtype_t)0,    NX_LittleEndian, "ARM 64"},
    {NULL, 0, 0, NX_UnknownByteOrder, NULL}
};
const NXArchInfo *NXGetAllArchInfos(void) { return g_all; }
const NXArchInfo *NXGetArchInfoFromName(const char *name) {
    const NXArchInfo *i;
    for (i = g_all; i->name; i++) if (strcmp(i->name, name) == 0) return i;
    return NULL;
}
const NXArchInfo *NXGetArchInfoFromCpuType(cpu_type_t c, cpu_subtype_t s) {
    const NXArchInfo *i;
    (void)s;
    for (i = g_all; i->name; i++) if (i->cputype == c) return i;
    return NULL;
}
const NXArchInfo *NXGetLocalArchInfo(void) { return NXGetArchInfoFromName("x86_64"); }
EOF
    clang -O2 -w -I"$TOOLS/../include" -c /tmp/kst_arch_stub.c -o /tmp/kst_arch_stub.o \
        || { echo "arch stub FAILED"; exit 1; }
    clang -O2 -w -I"$TOOLS/../include" \
        -include "$TOOLS/../include/linux_compat.h" \
        -c "$SWAPC" -o /tmp/kst_swap.o \
        || { echo "swap.c compile FAILED"; exit 1; }
    clang -O2 -w -I"$TOOLS/../include" \
        -include "$TOOLS/../include/linux_compat.h" \
        "$REPO/xnu/SETUP/kextsymboltool/kextsymboltool.c" \
        -o "$TOOLS/kextsymboltool" \
        /tmp/kst_arch_stub.o /tmp/kst_swap.o -luuid -lstdc++ \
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
    OTHER_CFLAGS="-w -fcommon -fno-strict-aliasing \
      -fno-unique-internal-linkage-names \
      -Wno-implicit-function-declaration -Wno-int-conversion \
      -Wno-incompatible-pointer-types -Wno-return-mismatch" \
    OTHER_CXXFLAGS="-std=gnu++98 -w -fapple-kext \
      -fno-unique-internal-linkage-names" \
    TARGET_CONFIGS="DEVELOPMENT ARM S5L8740_N31" \
    all 2>&1 | tee "$BUILD/build-pass.log"

RC=${PIPESTATUS[0]}
KOUT=$BUILD/xnu-obj/DEVELOPMENT_ARM_S5L8740_N31

if [ "$RC" = 0 ] && [ ! -f "$KOUT/mach_kernel" ]; then
    # the top-level Makefile swallows sub-make failures
    echo "=== make returned 0 but mach_kernel is missing ==="
    RC=1
fi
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

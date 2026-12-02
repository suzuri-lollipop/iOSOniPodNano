#!/bin/bash
# Build a cc_kext replacement (static lib of C++ runtime stubs the kernel
# link needs; XNU's libkern provides operator new/delete).
# Usage: mk_cc_kext.sh OUT.a [harvest-log ...]
# Stubs the classic cc_kext symbol set, PLUS any __cxa_/__aeabi_/__gxx_/
# _ZSt symbols reported undefined in the harvest log(s).
set -euo pipefail
OUT=$1; shift || true
LOGS=("$@")
SRC=$(mktemp -d)
trap 'rm -rf "$SRC"' EXIT

SYMS='__cxa_guard_acquire __cxa_guard_release __cxa_guard_abort __cxa_pure_virtual
__cxa_atexit __cxa_finalize __cxa_vec_new __cxa_vec_cctor __cxa_vec_delete
__cxa_vec_delete2 __cxa_vec_delete3 __cxa_vec_ctor __cxa_vec_dtor
__cxa_vec_cleanup __gxx_personality_v0 __gxx_personality_sj0
__aeabi_atexit __aeabi_unwind_cpp_pr0 __aeabi_unwind_cpp_pr1
_ZSt9terminatev __ZSt9terminatev __cxa_throw_bad_array_new_length'
# NOTE: __cxa_pure_virtual is provided by libkern/OSRuntime.cpp — do not stub.

# extend from harvest log: any undefined __cxa_/__aeabi_/__gxx_/personality
for log in "${LOGS[@]:-}"; do
    [ -f "$log" ] || continue
    extra=$(grep -oE '"(__cxa_|__aeabi_|__gxx_|_ZSt|__ZSt)[A-Za-z0-9_]+"' "$log" 2>/dev/null | tr -d '"' | sort -u || true)
    [ -n "$extra" ] && SYMS="$SYMS $extra"
done
SYMS=$(echo "$SYMS" | tr ' ' '\n' | grep -v '^$' | sort -u)

i=0
{
echo '/* generated cc_kext replacement */'
echo 'typedef unsigned long size_t;'
echo 'typedef int bool;'
echo 'void *memset(void*, int, size_t);'
echo 'int __cxa_guard_acquire(void *g) { char **p = (char**)g; if (*p) return 0; *p = (char*)1; return 1; }'
echo 'void __cxa_guard_release(void *g) { (void)g; }'
echo 'void __cxa_guard_abort(void *g) { (void)g; }'
# __cxa_pure_virtual comes from libkern/OSRuntime.cpp; do not emit.
echo 'int __cxa_atexit(void (*f)(void*), void *a, void *d) { (void)f;(void)a;(void)d; return 0; }'
echo 'int __aeabi_atexit(void *o, void (*f)(void*), void *d) { (void)o;(void)f;(void)d; return 0; }'
echo 'void __cxa_finalize(void *d) { (void)d; }'
echo 'int __gxx_personality_v0(void) { return 8; }'
echo 'int __gxx_personality_sj0(void) { return 8; }'
echo 'void __aeabi_unwind_cpp_pr0(void) {}'
echo 'void __aeabi_unwind_cpp_pr1(void) {}'
for s in $SYMS; do
    case "$s" in
        __cxa_guard_acquire|__cxa_guard_release|__cxa_guard_abort|__cxa_pure_virtual|__cxa_atexit|__cxa_finalize|__aeabi_atexit|__gxx_personality_v0|__gxx_personality_sj0|__aeabi_unwind_cpp_pr0|__aeabi_unwind_cpp_pr1) ;;
        _ZSt9terminatev|__ZSt9terminatev) echo 'extern void __cxa_pure_virtual(void);'; echo "void $s(void) { for(;;); }" ;;
        __cxa_vec_*|__cxa_throw_bad_array_new_length)
            i=$((i+1))
            echo "void ${s}(void) { }" ;;
        *) i=$((i+1)); echo "void ${s}(void) { }" ;;
    esac
done
} > "$SRC/cc_kext.c"

for triple in armv7-apple-ios4.0 armv7s-apple-ios6.0; do
    clang -target "$triple" -Os -ffreestanding -fno-exceptions -fno-rtti \
        -c "$SRC/cc_kext.c" -o "$SRC/cc_kext.o" 2>/dev/null && break
done
[ -f "$SRC/cc_kext.o" ] || { echo "cc_kext compile failed"; clang -target armv7-apple-ios4.0 -Os -ffreestanding -c "$SRC/cc_kext.c" -o /dev/null; exit 1; }

# Suffixed builtin references (_memcpy.96, _memset.116, ...): emitted by clang
# when inlined memset/memcpy fallbacks take an out-of-line path. Provide
# trampolines to the real kernel implementations via assembly aliases.
ALIASES=""
for log in "${LOGS[@]:-}"; do
    [ -f "$log" ] || continue
    a=$(grep -hoE '"_(memcpy|memset|memmove)\.[0-9]+"' "$log" 2>/dev/null | tr -d '"' || true)
    [ -n "$a" ] && ALIASES="$ALIASES
$a"
done
ALIASES=$(echo "$ALIASES" | grep -v '^$' | sort -u || true)
MEMBERS=("$SRC/cc_kext.o")
if [ -n "$ALIASES" ]; then
    {
        echo '	.text'
        echo '	.syntax unified'
        echo '	.code 32'
        for s in $ALIASES; do
            base=${s%.*}
            echo "	.globl $s"
            echo '	.align 2'
            echo "$s:"
            echo "	b $base"
        done
    } > "$SRC/aliases.s"
    clang -target armv7-apple-ios4.0 -c "$SRC/aliases.s" -o "$SRC/aliases.o"
    MEMBERS+=("$SRC/aliases.o")
    echo "cc_kext: $(echo "$ALIASES" | wc -l) builtin trampolines"
fi

mkdir -p "$(dirname "$OUT")"
rm -f "$OUT"
llvm-ar rc "$OUT" "${MEMBERS[@]}"
llvm-ranlib "$OUT" 2>/dev/null || true
ls -l "$OUT"

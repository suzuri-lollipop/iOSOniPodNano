#!/bin/bash
# Linker wrapper translating modern clang driver flags for open-source ld64
# (built into build/ld64/bin/arm-apple-darwin11-ld via n31/tools/build_ld64.sh).
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$SCRIPT_DIR/../.." && pwd)"

if [ -n "${N31_LD_BIN:-}" ] && [ -x "${N31_LD_BIN}" ]; then
    LD_BIN="${N31_LD_BIN}"
elif [ -x "${REPO}/build/ld64/bin/arm-apple-darwin11-ld" ]; then
    LD_BIN="${REPO}/build/ld64/bin/arm-apple-darwin11-ld"
else
    echo "ERROR: armv6/armv7 ld64 not built. Run './start deps' or 'bash n31/tools/build_ld64.sh'." >&2
    exit 1
fi

# driver mode (default, macOS): clang driver already parsed -arch/-Wl/...
# direct mode (Linux, N31_LD_MODE=direct): we are invoked as LD directly, so
# the modern clang driver never saw these flags. Translate driver-only forms
# into raw ld64 arguments and make sure -arch survives.
MODE="${N31_LD_MODE:-driver}"

ARGS=()
HAVE_ARCH=0
while [ $# -gt 0 ]; do
    case "$1" in
        -platform_version)
            # -platform_version ios <min> <sdk> -> -ios_version_min <min>
            ARGS+=("-ios_version_min" "$3")
            shift 4
            ;;
        -mllvm|-lto_library)
            shift 2
            ;;
        -new_linker|-ld_classic|-dynamic)
            shift
            ;;
        -arch)
            HAVE_ARCH=1
            ARGS+=("$1" "$2")
            shift 2
            ;;
        -Wl,*)
            if [ "$MODE" = direct ]; then
                IFS=',' read -ra _parts <<< "${1#-Wl,}"
                ARGS+=("${_parts[@]}")
            else
                ARGS+=("$1")
            fi
            shift
            ;;
        -target)
            [ "$MODE" = direct ] && shift 2 || { ARGS+=("$1" "$2"); shift 2; }
            ;;
        -miphoneos-version-min=*)
            ARGS+=("-ios_version_min" "${1#*=}")
            shift
            ;;
        -nostdlib|-fapple-kext|-no-pie|-pie|-fuse-ld=*)
            [ "$MODE" = direct ] && shift || { ARGS+=("$1"); shift; }
            ;;
        *)
            ARGS+=("$1")
            shift
            ;;
    esac
done
if [ "$MODE" = direct ] && [ "$HAVE_ARCH" = 0 ]; then
    ARGS=("-arch" "armv7" "${ARGS[@]}")
fi
exec "$LD_BIN" "${ARGS[@]}"

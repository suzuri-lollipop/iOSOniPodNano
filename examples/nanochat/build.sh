#!/bin/bash
# Builds NanoChat.app (armv6, iOS 4) with the same toolchain as iOSOniPodNano:
# clang -target armv6-apple-ios4.0 + open-source ld64 + link stubs from n31/sdk.
# No Xcode and no iOS SDK needed.
# Output: build/nanochat/NanoChat.app (for the emulator) and build/nanochat/NanoChat.ipa.
set -euo pipefail
source "$(dirname "$0")/common.sh"
need_repo

LD="$REPO/n31/tools/ld_wrapper.sh"
STUBS="$REPO/n31/sdk/armv6"
[ -f "$STUBS/libSystem.B.dylib" ] || sh "$REPO/n31/sdk/build_stubs.sh"

# UIKit link stub (the real UIKit lives in the dyld shared cache on the iPod).
mkdir -p "$OUT/stubs"
if [ ! -f "$OUT/stubs/UIKit" ]; then
    echo "== UIKit stub"
    printf 'int UIApplicationMain(int a, char **b, void *c, void *d) { return 0; }\n' > "$OUT/stubs/uikit.c"
    clang -target armv6-apple-ios4.0 -O2 -c "$OUT/stubs/uikit.c" -o "$OUT/stubs/uikit.o"
    "$LD" -arch armv6 -dylib -iphoneos_version_min 4.0 \
        -install_name /System/Library/Frameworks/UIKit.framework/UIKit \
        "$OUT/stubs/uikit.o" "$STUBS/libSystem.B.dylib" -o "$OUT/stubs/UIKit"
fi

rm -rf "$APP" "$OUT/Payload" "$OUT/NanoChat.ipa"
mkdir -p "$APP"

echo "== Compiling nanochat.c"
clang -target armv6-apple-ios4.0 -O2 -fno-stack-protector -Wall \
    -c "$NANOCHAT/app/nanochat.c" -o "$OUT/nanochat.o"

echo "== Linking (ld64, armv6, iOS 4.0)"
"$LD" -arch armv6 -iphoneos_version_min 4.0 -e __start \
    "$OUT/nanochat.o" "$STUBS/libSystem.B.dylib" "$STUBS/libobjc.A.dylib" "$OUT/stubs/UIKit" \
    -o "$APP/NanoChat"

cp "$NANOCHAT/app/Info.plist" "$APP/Info.plist"
plutil -convert binary1 "$APP/Info.plist"
# Icons go in as Apple "CgBI" PNGs, the format of the stock app icons (what Xcode's
# pngcrush produces). The source PNGs in app/ stay normal and editable.
for icon in Icon.png Icon@2x.png; do
    [ -f "$NANOCHAT/app/$icon" ] && python3 "$NANOCHAT/tools/png_to_cgbi.py" "$NANOCHAT/app/$icon" "$APP/$icon"
done
printf 'APPL????' > "$APP/PkgInfo"

# Explicit permissions: SpringBoard runs as "mobile" and must be able to read Info.plist
# and the icons, otherwise it silently skips the app (source files may be 600).
chmod 755 "$APP" "$APP/NanoChat"
find "$APP" -type f ! -name NanoChat -exec chmod 644 {} +

echo "== Packaging IPA"
mkdir -p "$OUT/Payload"
cp -R "$APP" "$OUT/Payload/"
(cd "$OUT" && zip -qr NanoChat.ipa Payload && rm -rf Payload)

file "$APP/NanoChat" || true
echo "Done: $APP and $OUT/NanoChat.ipa"

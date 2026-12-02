#!/bin/bash
# Copies build/NanoChat.app into the emulator's iOS 4.2.1 image
# (iOSOniPodNano/build/ios4.img) and registers it in SpringBoard's install cache.
# Only touches the image file on the Mac, NOT an iPod. The emulator must be closed.
set -euo pipefail
source "$(dirname "$0")/common.sh"
need_repo
need_image_closed
[ -d "$APP" ] || { echo "Missing $APP. Run ./examples/nanochat/build.sh first." >&2; exit 1; }

if [ ! -f "$EMU_IMG.before-nanochat" ] && [ ! -f "$EMU_IMG.przed-nanochat" ]; then
    echo "== Backing up the image -> $EMU_IMG.before-nanochat"
    cp "$EMU_IMG" "$EMU_IMG.before-nanochat"
fi

img_mount
echo "== Copying NanoChat.app to /Applications"
rm -rf "$MNT/Applications/NanoChat.app"
ditto --noqtn "$APP" "$MNT/Applications/NanoChat.app"
chmod -R u+rwX,go+rX "$MNT/Applications/NanoChat.app"
python3 "$NANOCHAT/tools/add_to_install_cache.py" "$MNT" "/Applications/NanoChat.app"
# Icons: an app added offline is missing from the LaunchServices database, and SpringBoard
# then shows it as a blank tile. Remove the database (and SpringBoard's icon cache); iOS
# rebuilds both on the next boot with every app registered.
CACHES="$MNT/private/var/mobile/Library/Caches"
rm -f "$CACHES"/com.apple.LaunchServices-*.csstore
[ -d "$CACHES/com.apple.IconsCache" ] && find "$CACHES/com.apple.IconsCache" -mindepth 1 -delete
echo "  [icons] reset LaunchServices database and icon cache (rebuilt on next boot)"
img_finish

echo "Done. NanoChat is in the emulator image. Next: ./set_key_emu.sh and ./run_emu.sh"

# NanoChat: a Claude chat app for iOS on iPod nano

<img src="docs/screenshot.png" width="240" align="right" alt="NanoChat running in NanoEmu">

An example third-party iOS 4.2.1 app for iOS on iPod nano: a chat client for the Claude API
that gets online over **Bluetooth PAN** and talks to `api.anthropic.com` directly over HTTPS
(TLS 1.2/1.3 via `libn31tls.dylib`).

It is also a small template for building your own iOS apps for the port **without Xcode or an
iOS SDK**: plain C on top of the Objective-C runtime (like `n31/tools/n31_ui_tweak.c`), built
with the port's own `clang -target armv6-apple-ios4.0` + ld64 toolchain and link stubs.

> **Status:** tested end to end in NanoEmu (iOS 4.2.1): app → Bluetooth PAN → PAN router →
> HTTPS → Claude API. **Not tested on real hardware.**

## Running it in NanoEmu

Prerequisites from the repo root: `./start deps`, `./start build`, `./start build-emu`,
`./start rootfs 4`. You also need an Anthropic API key from the
[Claude Console](https://platform.claude.com).

```sh
cd examples/nanochat
./build.sh          # builds build/nanochat/NanoChat.app (+ .ipa)
./install_emu.sh    # copies it into build/ios4.img (backs up the image first)
./set_key_emu.sh    # optional: store the API key from the Mac instead of typing it on the iPod
./run_emu.sh        # starts n31_pan_router.py and NanoEmu with NANO7_BT_PEER_PAN=1
```

In iOS: **Settings → General → Bluetooth** → turn it on → tap the emulated hotspot and wait
for "Connected", then open **NanoChat**. Without the Bluetooth step there is no network.

Chat commands: `/new` starts a new conversation, `/key` goes back to the setup screen.
`./clear_key_emu.sh` removes the stored key from the image.

## How it's built

- `app/nanochat.c`: the whole app (UIKit via `objc_msgSend`, `NSURLConnection` on a background
  thread, `NSUserDefaults` for settings). iOS 4 has no `NSJSONSerialization`, so the request
  JSON is built and the response parsed by hand.
- `build.sh`: compiles and links against `n31/sdk/armv6` stubs plus a one-function UIKit stub,
  entry point `__start` (no `crt1.o`), then packages `NanoChat.app` and `NanoChat.ipa`.
- `install_emu.sh`: mounts the raw HFS+ image, copies the app to `/Applications`, adds it to
  `com.apple.mobile.installation.plist` (a `uicache` equivalent), then runs
  `hfs_fix_owners.py` and `fsck_hfs` like `build_ios4_rootfs.py`.
- `tools/png_to_cgbi.py`: converts the icon PNGs to Apple's CgBI format at build time.
- `tools/hfs_inspect.py`: lists files, modes and owners inside the raw image without mounting
  it (handy for debugging SpringBoard issues).

## Things we learned (may help other app developers)

- **Link UIKit, don't `dlopen` it.** `libn31ui.dylib`'s constructor returns early when
  `objc_getClass("UIApplication")` is nil, so an app that loads UIKit lazily gets no tweak:
  the keyboard stays 320 px wide and is cut off on the 240 px screen.
- **Bundle ID `com.n31.*`** gets the native 240×432 layout by default (third-party IDs default
  to Scale to Fill).
- **Make `Info.plist` world-readable.** SpringBoard runs as `mobile`; if `Info.plist` is mode
  600 the app silently disappears from the home screen.
- **Blank home-screen icon for an app copied into the image.** Adding the app to
  `com.apple.mobile.installation.plist` gives it a tile and a label, but the icon stays blank
  until the app is also in the LaunchServices database. Deleting
  `/var/mobile/Library/Caches/com.apple.LaunchServices-*.csstore` makes iOS rebuild it on the
  next boot (`install_emu.sh` does this). SpringBoard draws these icons as-is, without masking,
  so the PNG needs its own rounded corners with real transparency.
- **"Cannot allocate memory" from `NSURLConnection`** means there is no network interface up,
  i.e. Bluetooth PAN isn't connected.

# iOS on iPod nano

![Screenshot of iOS on iPod nano](resources/iOS-on-iPod-nano.png)

Say hello to the world’s lightest iOS device at just 31 grams. When running iPhone OS 1 up to iOS 10, iPod nano 7th generation transforms into an entirely different class of device, letting you take iconic iOS apps and games wherever you go. iOS on iPod nano supports GPU acceleration with OpenGL ES 1.1, multi-touch, storage, audio, microphone, accelerometer, and USB.

Contributions are welcome! See [Contributing to iOS on iPod nano](#contributing-to-ios-on-ipod-nano), join the [iOS and NanoApps Discord](https://discord.gg/Er3KJwaCMg), and share your setup on [r/ipod](https://www.reddit.com/r/ipod/).

## Installing iOS on iPod nano

⏳ A small number of iPod nano 7th generation (2012) may no longer start up after installing iOS. If your iPod nano no longer starts up, [follow recovery instructions here](https://github.com/nfzerox/iOSOniPodNano/issues/2#issuecomment-7251043649). Direct downloads have been temporarily removed, and will be reissued after fixes become available.

1. [Install the latest version of NanoApps](https://github.com/nfzerox/NanoApps#download-and-install-nanoapps) on iPod nano.
2. [Download your favorite iOS release](https://github.com/nfzerox/iOSOniPodNano/releases) (temporarily removed). Unzip it, and copy the "iOS" folder to the top level of your iPod's disk in Finder or File Explorer.
3. Open the iOS app on iPod nano, choose a version of iOS, and tap Boot.

To restart from iOS back to nanoOS, press and hold Home and Power. To allow iPod nano to be locked and put into sleep, turn off Settings > Advanced > Skip Lock.

iPhone OS 2 and iPhone OS 3 are recommended for optimal performance. iOS 4 up to iOS 6 trades performance for app compatibility. iOS 7 up to iOS 10 are extremely slow and mostly provided for hobbyists to experiment with. iPhone OS 1 exhibits graphical corruption issues.

All iOS releases share the same xnu_ios.bin kernel file, and you can have multiple iOS filesystem images under the "iOS" folder at the top level of your iPod's disk. You can switch between them in the iOS app, or choose to automatically boot to iOS instead of nanoOS.

If you run into issues or need help with setup, point [Codex](https://chatgpt.com/codex), [Antigravity](https://antigravity.google), or [Claude Code](https://claude.com/product/claude-code) at this repository, then ask it to diagnose live and fix the issue. Because many issues can be specific to your setup, or apps and games you'd like to run, this is usually the easiest way to fix issues. If you find a solution, please [open a pull request](https://github.com/nfzerox/iOSOniPodNano/pulls). Contributions are welcome!

Power users and developers can open Terminal on Mac and run the following command, which builds iOS on iPod nano from source, offers more installation options and flexibility, inlcuding the ability to set a different partition size for iOS, or run iOS in the NanoEmu emulator:

```sh
git clone https://github.com/nfzerox/iOSOniPodNano.git
cd iOSOniPodNano
./start
```

### Windows support

iOS on iPod nano also installs from Windows with no Unix tools required — just [Python 3.10+](https://www.python.org/downloads/) and [Git for Windows](https://git-scm.com/download/win):

```bat
git clone https://github.com/nfzerox/iOSOniPodNano.git
cd iOSOniPodNano
start.cmd install 4
```

`start.cmd` is the same CLI as `./start`. On Windows, iPhone OS 1 up to iOS 4.2.1 rootfs images are built natively in pure Python (vfdecrypt, UDIF expansion, and the case-sensitive HFS+ volume builder all live in [n31/tools/n31_dmg.py](n31/tools/n31_dmg.py) and [n31/tools/n31_hfs.py](n31/tools/n31_hfs.py)), images are deployed in checkpointed waves with FlushFileBuffers + volume-dismount safety and verified bit-exact via SHA-256. iOS 4.3 and later currently require the macOS path for their mbxglengine GPU shim. Mach-O artifacts that cannot be built on a Windows host (the XNU kernel bundle `xnu_ios.bin`, `bootstrap.bin`, `libn31ui.dylib`, `libn31tls.dylib`, `bluetool`) are downloaded automatically from GitHub Release assets published by the [macos-kernel](.github/workflows/macos-kernel.yml) workflow; enable Actions on your fork and run `gh workflow run macos-kernel.yml` once, or set `N31_CI_REPO` to the repo that publishes them. The NanoEmu emulator remains macOS-only.

## Contributing to iOS on iPod nano

All contributions are welcome! A physical iPod nano is recommended for hardware qualification, performance tuning and driver bringup, but is not required to contribute! Run `./start` and start iOS in the NanoEmu emulator, and press `h` for home, or `p` for power.

Good places to start include:
- Support video playback, deep sleep and wake, and radio
- Performance optimizations, especially for iOS 7 and later
- Expand GLES 2.0 coverage to support more apps and games
- Fix layout issues when running apps at the iPod nano display size
- Improve Bluetooth compatibility with headphones, speakers, and Internet Sharing
- Support accessories such as Lightning headphones, USB adapters, docks, and more
- Support installing and developing iOS on iPod nano when using Linux (Windows installer, wave-deploy, and iPhone OS 1 - iOS 4.2.1 rootfs building are supported)

## Technical Overview

Bringing iPhone OS 1 through iOS 10 to the iPod nano 7th generation builds on [xnu-hd2](https://github.com/Garysss123/xnu-hd2), adapting its ARM XNU kernel to the iPod nano SoC using the hardware documentation from [NanoOS](https://github.com/j-w-i/NanoOS) and an initial QEMU emulator from [NanoEmu](https://github.com/tenspav/NanoEmu) (forked into [third_party/NanoEmu](third_party/NanoEmu)). On real hardware, the on-device iOS NanoApp and optional `silver_resident` auto-boot plugin hand off directly to a lightweight [XNU bundle loader](n31/xboot/pack_bundle.py), locating `/iOS/iOS <version>.img` extents on either HFS+ or FAT32 formatted iPods without modifying the RetailOS system partition.

Rather than maintaining ten separate kernels, the iOS 4-era XNU kernel from [xnu-hd2](https://github.com/Garysss123/xnu-hd2) is stretched in both directions, down to iPhone OS 1's legacy Mach and IOKit conventions, and up through iOS 10's newer syscalls, Mach VM flags, IOSurface semantics, and dyld shared cache interfaces. Each release pairs this unified kernel with a stock Apple userland assembled by [per-version rootfs builders](n31/tools) from the matching iPod touch or iPhone IPSW of that era.

Because iPod nano only has 64 MB of RAM, an in kernel [LZ4 memory compressor](xnu/osfmk/vm/n31_zpager.c) works alongside aggressive LaunchDaemon trimming to yield roughly 80 MB of effective memory, which gets close enough to the 128 MB iPod touch 1st and 2nd generation for full iOS userlands to stay responsive. Storage runs directly on internal flash through a [custom NAND driver](xnu/iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/n31_nand.c) and [block device layer](xnu/iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/N31BlockDev.cpp) with DMA pipelining and persistent writes.

Graphics acceleration takes advantage of a happy coincidence: iPod nano carries the same PowerVR MBX Lite GPU as the iPod touch 2nd generation. Through iOS 4.2.1, Apple's native OpenGL ES 1.1 userland driver runs directly over our [MBX hardware driver](xnu/iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/n31_mbx_hw.c), [IOKit accelerator](xnu/iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/AppleMBXDevice.cpp), and [zero-copy MIPI-DSI display pipeline](xnu/iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/IOS7LeoDisplay.cpp). From iOS 4.3 through iOS 10, an [OpenGL ES 2.0 translation shim](n31/tools/n31_gles2_mbx.c) wraps that same native GLES 1.1 driver so newer versions of SpringBoard and apps remain hardware-accelerated.

Board peripherals are wired into standard iOS subsystems across releases: [multi-touch](xnu/iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/n31_touch_transport.c), [PMU, backlight, RTC, buttons, and accelerometer](xnu/iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/N31PMU.cpp), [audio DAC, microphone, and Bluetooth](xnu/iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/N31Peripherals.cpp) backed by a [BSD/kernel-control UART transport](xnu/bsd/kern/n31_bt_bsd.c) and automatic [Bluetooth firmware extraction](n31/tools/extract_bt_firmware.py) from the connected iPod, plus [DWC2 USB gadget and USBMux](xnu/bsd/kern/n31_usbmux.c). On the userland side, a lightweight [UIKit and SpringBoard adapter](n31/tools/n31_ui_tweak.c) adapts the iOS user interface, keyboard, and per-app Zoom settings onto the 240×432 display, while an [mbedTLS SecureTransport shim](n31/tools/n31_tlsfix.c) brings modern TLS 1.2/1.3 HTTPS to classic releases.

## Credits

iOS on iPod nano is made possible with the culmination of these community research and projects combined with recent advances in agentic coding:

- [xnu-hd2](https://github.com/Garysss123/xnu-hd2) provides the upstream ARM XNU kernel port, IOKit display and HID architecture that this port adapts to iPod nano.
- [NanoEmu](https://github.com/tenspav/NanoEmu) provides the QEMU-based iPod nano emulator and PowerVR MBX Lite software rasterizer used for development and testing.
- [NanoOS](https://github.com/j-w-i/NanoOS) documents the iPod nano hardware registers, display, touch, audio, PMU, and flash interfaces.
- [FreeMyiPod U-Boot](https://github.com/freemyipod/u-boot) provides the U-Boot bootloader used for DFU kernel loading.
- [NanoApps](https://github.com/nfzerox/NanoApps) provides the homebrew runtime used to chainload directly into the XNU bundle loader.

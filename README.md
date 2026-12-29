# Linux 7.2 + Alpine on the Miia MT-101 tablet

Replace Android on the **Miia MT-101** (10.1", Rockchip RK3066, 2013) with the official Linux 7.2.9 kernel plus a
few patches, and a small [Alpine Linux](https://alpinelinux.org) 3.25 system.

**→ [Step-by-step guide: build and install](docs/INSTALL.md)**

This repository has the kernel patches, the kernel configuration and the scripts that build
everything from source. The result is a minimal text system: Wi-Fi, Bluetooth, SSH and a console on the
screen. There is no desktop.

> ⚠️ **At your own risk.** Installing erases Android's internal storage, and a mistake can make the tablet
> unusable. Make the backup in the guide before you write anything. It was developed and tested on
> **one** tablet: model `MT-101`, board `ZM1003-MB V1.6`, firmware `YingLiPu.ZM1003.V.1.2 20130502` (Android
> 4.1.1). Many tablets of those years look the same and have the same chip, but other panels, voltages and pins:
> **do not use it there**.

## What works

| Part | Status |
|---|---|
| Display (1024×600), backlight | ✅ native driver (`rockchip-drm`) |
| Touch | ✅ |
| Buttons (power, volume down) | detected, not checked one by one |
| Internal memory (raw NAND, 16 GB) | ✅ read and write, with our driver for Rockchip's format ([limits](docs/HARDWARE.md#nand)) |
| Wi-Fi (2.4 GHz) | ✅ |
| Bluetooth | ✅ scan and connection tested with a PC, at short range. Keyboards, mice and remotes: enabled, not tested. Audio: not set up |
| USB to a PC | ✅ serial + network, with DHCP for the PC |
| GPU (Mali-400) | ✅ `lima`, OpenGL ES 2.0 with Mesa (packages to add) |
| Video decoder (H.264, MPEG-2, VP8) | ✅ `hantro-vpu`, H.264 used with a camera stream |
| Charging, battery level | ✅ with its power supply, not from USB. The percentage is an estimate from the voltage |
| Clock, temperature, CPU frequency | ✅ 312 to 1200 MHz; slows down at 70 °C, turns off at 100 °C |
| Sound (WM8960) | ✅ built-in speaker and microphone (one, the same signal on both channels); headphones not tested |
| Restart into the loader or the recovery | ✅ `reboot-to` |
| Accelerometer | detected, values not checked |
| Power off, suspend, microSD, HDMI | not tested or not described in the device tree |
| Cameras | ✅ rear GC2035 (1600x1200 at 6 fps, 800x600 at 12 fps) and front GC0308 (640x480 at 25 fps), one at a time: `take-photo rear`. Fixed focus; colours are warm under artificial light, not tested in daylight |

About 1000 MB of RAM are available.

## What is not here

- **Android's files.** Nothing from the original firmware is needed, except the panel configuration and the
  battery tables, which are numbers in the device tree. The way back to Android is **your own backup**.
- **Realtek's firmware** for Wi-Fi and Bluetooth: it comes from Alpine's `linux-firmware` packages.

Your data stays in `private/`, which git ignores. The system you build contains your SSH key: **do not share
your `rootfs.tar.gz`**.

## Contents

| Path | Contents |
|---|---|
| `patches/` | 11 kernel patches on top of Linux 7.2.9 ([what each one does](patches/README.md)) |
| `config/mt101.config` | kernel options |
| `initramfs/init` | starts USB and the NAND, then Alpine or rescue mode |
| `rootfs/` | files added to Alpine |
| `src/reboot-mode.c` | restart into the loader or the recovery |
| `scripts/` | download, backup, build and install |
| `tests/` | NAND and battery simulators for the PC, Wi-Fi antenna tools |
| `keys/alpine/` | Alpine's public package signing keys |
| `docs/` | [installation](docs/INSTALL.md) and [hardware notes](docs/HARDWARE.md) |

## License

GPL-2.0, see [LICENSE](LICENSE). Files with their own license header keep it. Not affiliated with Miia or
Rockchip.

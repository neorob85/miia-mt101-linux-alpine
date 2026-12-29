# Hardware and boot notes

## Components

| Function | Part | Connection |
|---|---|---|
| SoC | Rockchip RK3066, 2× Cortex-A9 | |
| GPU | ARM Mali-400 MP4 | |
| Video codec | Hantro G1/H1 | |
| RAM | 1 GB DDR3 (4× Hynix H5TQ2G83CFR) | |
| Internal memory | 2× Hynix H27UCG8T2ATR, raw MLC NAND, 16 GB | NFC, CS0 and CS2 |
| PMIC, RTC | TI TPS659102 | I²C 1 `0x2d` |
| Display | 10.1" 1024×600, label `H-H101D-27I` | RGB → LVDS converter MS90C385B |
| Backlight | PWM 2, inverted | |
| Touch | Solomon SSD2533 | I²C 2 `0x48` |
| Sound | Wolfson WM8960 | I²C 0 `0x1a` + I²S |
| Accelerometer | Freescale MMA7660 | I²C 0 `0x4c` |
| Wi-Fi and Bluetooth | Realtek RTL8723AU | USB `0bda:0724`, behind a GL850G hub |
| Cameras | GalaxyCore GC2035 (rear, `0x3c`) and GC0308 (front, `0x21`), 8-bit bus on CIF0 | I²C 3 |
| Battery | voltage only, no fuel gauge | SARADC channel 0 |

Board: `ZM1003-MB V1.6`. Kernel messages also go to the `UART-RX`/`UART-TX` pads next to the SoC (115200 baud,
**3.3 V**; not tested).

The tablet has two USB ports. The normal one goes to the PC; the OTG one is not used here.

## Partitions

The map comes from Rockchip's `parameter` file at the start of the NAND. It is not changed.

| Partition | First sector | Size | Use |
|---|---|---|---|
| `parameter` | `0x0` | 4 MiB | the map itself: never write it |
| `misc` | `0x2000` | 4 MiB | not changed |
| `kernel` | `0x4000` | 8 MiB | Android's kernel, **also used by the recovery**: not changed |
| `boot` | `0x8000` | 16 MiB | our kernel and initramfs |
| `recovery` | `0x10000` | 16 MiB | not changed |
| `backup` | `0x18000` | 384 MiB | not changed |
| `cache` | `0xD8000` | 128 MiB | not used |
| `userdata` | `0x118000` | 2 GiB | Android's apps, not used |
| `kpanic` | `0x518000` | 4 MiB | not used |
| `system` | `0x51A000` | 800 MiB | Android's system, not used |
| `user` | `0x6AA000` | 12 GiB | Alpine, ext4 with label `alpine` |

In Linux they are `/dev/rkftl-<name>`. Those up to `backup` are always read-only.

## What the loader wants

The Rockchip loader (2013-03-07, version 1.26) stays as it is, in blocks outside these partitions.

- `boot` is an Android boot image with 16 KiB pages, but the `id` is a **SHA1 computed Rockchip's way**. With the
  normal one the loader says "SHA ERROR!" and stays in USB mode. See `scripts/mkbootimg.py`.
- The kernel goes to `0x60408000` and the loader itself is at `0x60E00000`: with the device tree appended, the
  kernel can be at most 10 403 840 bytes.
- The command line of the loader is for Android. Ours is fixed in the kernel, with the exact size of the
  initramfs: that is why `build-boot.sh` links the kernel again.
- Write from the loader in whole 4 MiB blocks: with holes, the next write damages the pages already written.
  `flash-boot.sh` always writes the whole partition. **Do not write partitions with `dd` from Android**: here it
  left unreadable pages.
- If the image in `boot` is not valid, the loader stays in USB mode and `boot` can be written again.

## NAND

The memory is raw NAND: wear leveling and bad blocks are the job of Rockchip's proprietary FTL. The driver
`rk30_ftl` uses the same format, so loader, recovery and Linux see the same data.

- After the loader, the recovery or a power cut the tables are rebuilt when Linux starts: about 10 seconds.
- Not implemented: moving data away from blocks that go bad while writing, and active wear leveling. At the first
  write error the disk becomes read-only until the next start. If the driver refuses to write, Alpine still starts
  and the changes stay in RAM.
- The memory is old and of a type that wears out: logs stay in RAM and swap is compressed RAM. **Keep a copy of
  what matters somewhere else.**

## Battery

The kernel only knows the voltage. While charging, the real charge is between the "charging" and the "on battery"
curve of the original kernel: the percentage stays still inside this range, and outside it moves by 1% every
45 s. The service `battery-level` saves it and gives it back at boot. Errors of several points are normal.

## Wi-Fi and Bluetooth

They share one antenna. The Linux driver left it to Bluetooth, and Wi-Fi was at −86 dBm; now it is −61 dBm in the
same position. Bluetooth loses about 20 dB: it works nearby. The service `link-watch` recovers the Wi-Fi chip if
it stops answering; as a last remedy it restarts the tablet, at most once every 6 hours.

## Watchdog

If the system hangs for 20 seconds, the tablet restarts by itself.

## Harmless messages in the kernel log

- `controller stalled (address 0x1a): reset` at boot: patch `0009` is doing its job
- `supply ... not found, using dummy regulator`
- `rk30_ftl ... stalls`: the page was read or written again

## Known problem

Once the tablet restarted by itself while 2.8 GB of zeros were being written. No data was lost and the cause is
not known.

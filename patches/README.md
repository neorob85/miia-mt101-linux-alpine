# Patches

On top of Linux 7.2.9, applied in order by `scripts/fetch-sources.sh`. They were written for this tablet.

| File | What it does |
|---|---|
| `0001` ssd2533 | driver for the touch controller |
| `0002` drm/rockchip | dithering for the 18-bit panel |
| `0003` device tree | describes the tablet |
| `0004` rk30_ftl | reads and writes the NAND in the format of Rockchip's proprietary FTL |
| `0005` SMP trampoline | starts the second CPU with a Thumb-2 kernel |
| `0006` clk rk3066 | restarts without hanging, and keeps USB working in the loader |
| `0007` dwc2 | makes the USB port of the Wi-Fi chip work |
| `0008` rtl8xxxu keys | Wi-Fi with `iwd`: without it there is no DHCP answer |
| `0009` i2c-rk3x | recovers the I²C controller when it stalls; without it there is often no sound |
| `0010` generic-adc-battery | battery percentage from the voltage |
| `0011` rtl8xxxu antenna | gives the antenna to Wi-Fi: about 25 dB more signal |

## Where the information comes from

- `0001`: datasheet of the SSD2533 and study of the vendor driver.
- `0003`: registers, symbols and tables read from the tablet while it was running Android.
- `0004`: the format has no public documentation. The driver was written by studying Rockchip's module
  `rk30xxnand_ko.ko` with a decompiler; the comments name the original functions (`orig: ...`). No file of the
  original is included.
- `0006`, `0011`: behaviour of the vendor kernel.

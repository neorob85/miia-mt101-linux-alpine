# Wi-Fi antenna

Tools used to find why Wi-Fi was weak (patch `0011`): they change the antenna switch of the RTL8723AU while the
driver is running. Only for curiosity: the patched driver already does the right thing.

- `rtlreg.c` reads and writes registers of the chip. Build it on the tablet: `apk add build-base linux-headers`,
  then `gcc -o /tmp/rtlreg rtlreg.c`
- `set-antenna.sh` sets one of the configurations, until the driver starts again
- `compare-antenna.sh` measures the signal of the networks around with each one

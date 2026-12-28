#!/bin/bash
# Bring the tablet to the Rockchip loader (USB 2207:300a), from Alpine, rescue mode, Android or TWRP.
# It only restarts the tablet, it writes nothing. To leave the loader: sudo rkdeveloptool reboot
. "$(dirname "$0")/common.sh"
need rkdeveloptool sudo nc
in_loader && exit 0
adb_state() { command -v adb >/dev/null && timeout 10 adb get-state 2>/dev/null || true; }
is_mt101() { [ "$(adb shell getprop ro.product.model | tr -d '\r')" = MT-101 ] || [ "${FORCE:-0}" = 1 ] || die "adb: this is not an MT-101 (FORCE=1 if you are sure)"; }
if nc -z -w2 "$USB_IP" 5000 2>/dev/null; then
	T=5 rescue 'sync; echo "" > /sys/kernel/config/usb_gadget/g1/UDC & sleep 1; killall watchdog; /sbin/reboot-mode loader' || true
elif timeout --foreground 15 "$ROOT/scripts/ssh.sh" reboot-to loader 2>/dev/null; then :
else case $(adb_state) in
	device)      # Android
		is_mt101; adb shell sync; timeout 10 adb reboot bootloader || true ;;
	recovery)    # in TWRP "adb reboot bootloader" does nothing: our program asks the kernel. TWRP has its own model name
		[ -s "$WORK/rootfs/usr/local/sbin/reboot-mode" ] || die "run scripts/build-rootfs.sh first"
		adb push "$WORK/rootfs/usr/local/sbin/reboot-mode" /tmp/reboot-mode >/dev/null
		timeout 10 adb shell 'chmod 755 /tmp/reboot-mode; sync; /tmp/reboot-mode loader' || true ;;
	*) die "the tablet does not answer (USB network, rescue mode, adb)" ;;
esac; fi
echo "waiting for the loader (if nothing happens, unplug the USB cable and plug it again)"
for _ in $(seq 90); do in_loader && exit 0; sleep 1; done
die "the tablet did not enter the loader: unplug the USB cable, plug it again and run this once more"

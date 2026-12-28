#!/bin/bash
# One command in the root shell of rescue mode (USB cable). Usage: rescue.sh 'command' [seconds]
#   rescue.sh reboot    leave rescue mode
. "$(dirname "$0")/common.sh"
need nc
[ $# -gt 0 ] || die "usage: rescue.sh 'command' [seconds]"
nc -z -w3 "$USB_IP" 5000 || die "no rescue shell on $USB_IP port 5000"
if [ "$1" = reboot ]; then T=5 rescue 'sync; echo "" > /sys/kernel/config/usb_gadget/g1/UDC & sleep 1; killall watchdog; /sbin/reboot-mode normal' || true; exit 0; fi
T=${2:-60} rescue "$1"

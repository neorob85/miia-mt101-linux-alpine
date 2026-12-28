#!/bin/sh
# Alternates the values of register 0x860 (antenna switch) three times; mean signal of the APs on each
D=$(readlink -f /sys/class/net/wlan0/device/..); N=$(printf /dev/bus/usb/%03d/%03d $(cat $D/busnum) $(cat $D/devnum)); R="/tmp/rtlreg $N"
trap '$R 860=66f60210 >/dev/null' EXIT
for k in 1 2 3; do for v in 210 110 310 010; do
	$R 860=66f60$v >/dev/null; sleep 2
	for j in 1 2; do iw dev wlan0 scan 2>&1; sleep 1; done | awk -v n=$v '/^BSS/{b=substr($2,1,17)} /command failed/{f++} /signal:/{s[b]+=$2;c[b]++} END{printf "%s ",n; for(b in s)printf " %s:%.0f(%d)",substr(b,1,2) substr(b,12),s[b]/c[b],c[b]; print f?" scan failed "f:""}'
	$R 860
done; done

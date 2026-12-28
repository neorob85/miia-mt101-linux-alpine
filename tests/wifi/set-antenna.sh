#!/bin/sh
# set-antenna.sh 210|110|110pta|210pta (temporary, until the driver starts again)
D=$(readlink -f /sys/class/net/wlan0/device/..); N=$(printf /dev/bus/usb/%03d/%03d $(cat $D/busnum) $(cat $D/devnum)); R="/tmp/rtlreg $N"
case $1 in
*pta) $R 040.1=20 870=300 874=22804000 6c4=55555555 6c8=0000ffff 6cc.1=00 858=aaaaaaaa 778.1=01 ;;
*) $R 040.1=00 870=07000760 874=22004000 6c4=0 6c8=0 6cc.1=00 858=569a569a 778.1=00 ;;
esac >/dev/null
$R 860=66f60${1%pta} >/dev/null

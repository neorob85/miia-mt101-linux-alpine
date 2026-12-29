#!/bin/bash
# Format the partition "user" (ext4) and write out/rootfs.tar.gz, then check every file.
# ERASES the partition "user" (the internal storage of Android). The tablet must be in rescue mode, on the
# USB cable: it starts by itself when there is no Alpine; from Alpine use "reboot-to rescue".
#   YES=1   do not ask
. "$(dirname "$0")/common.sh"
[ -s "$OUT/rootfs.tar.gz" ] && [ -s "$OUT/rootfs.sha256" ] || die "run scripts/build-rootfs.sh first"
need nc
nc -z -w3 "$USB_IP" 5000 || die "no shell on $USB_IP port 5000 (rescue mode, USB cable)"
rescue 'tr "\0" "\n" < /proc/device-tree/model' | grep -q 'Miia MT-101' || die "this is not an MT-101"
rescue 'grep -c " / ext4 " /proc/mounts' | grep -qx 0 || die "Alpine is running from there: reboot-to rescue first"
S=$(rescue 'cat /sys/class/block/rkftl-user/size'); [ "${S:-0}" -gt 16777216 ] || die "unexpected size of the partition user"
[ "$(rescue 'cat /sys/class/block/rkftl-user/ro')" = 0 ] || die "the NAND driver is read-only"
if [ "${YES:-0}" != 1 ]; then read -rp "This ERASES the partition user ($((S / 2097152)) GiB). Type ERASE: " a; [ "$a" = ERASE ] || die "cancelled"; fi
M=/tmp/newroot
echo "== ext4 on the partition user"
T=600 rescue "mkdir -p $M; umount $M 2>/dev/null; mke2fs -q -F -t ext4 -L alpine -m 1 -E nodiscard /dev/rkftl-user && mount -t ext4 -o noatime /dev/rkftl-user $M && echo FORMATTED" | tee -a /dev/stderr | grep -q FORMATTED || die "mke2fs"
echo "== copying the system ($(du -h "$OUT/rootfs.tar.gz" | cut -f1))"
T=5 rescue "(nc -l -p 5001 | gunzip | tar -x -C $M; echo \$? > /tmp/tar-done) >/tmp/tar.log 2>&1 &" || true
sleep 1; nc -N "$USB_IP" 5001 < "$OUT/rootfs.tar.gz"
T=900 rescue "i=0; while [ ! -s /tmp/tar-done ] && [ \$i -lt 800 ]; do sleep 1; i=\$((i+1)); done; cat /tmp/tar-done /tmp/tar.log; rm -f /tmp/tar-done; sync; echo SYNCED" | tee -a /dev/stderr | grep -q SYNCED || die "copy"
echo "== checking every file on the NAND"
T=5 rescue "nc -l -p 5001 > /tmp/rootfs.sha256 &" || true
sleep 1; nc -N "$USB_IP" 5001 < "$OUT/rootfs.sha256"
T=1200 rescue "sleep 1; umount $M; echo 3 > /proc/sys/vm/drop_caches; mount -t ext4 -o noatime /dev/rkftl-user $M; cd $M; wc -l < /tmp/rootfs.sha256; sha256sum -c /tmp/rootfs.sha256 2>&1 | grep -v ': OK\$' | head; sha256sum -c /tmp/rootfs.sha256 >/dev/null 2>&1 && echo ALL-GOOD; cd /; umount $M; sync" | tee "$WORK/install.log"
grep -q ALL-GOOD "$WORK/install.log" || die "some files are wrong: do not start this system, run the script again"
[ "$(sed -n 1p "$WORK/install.log")" = "$(wc -l < "$OUT/rootfs.sha256")" ] || die "the list of files did not arrive complete"
echo "Installed. Start it with: scripts/rescue.sh reboot"

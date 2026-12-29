#!/bin/bash
# Build the Alpine Linux armv7 system with the kernel modules: out/rootfs.tar.gz and out/rootfs.sha256
# (the list used to check every file on the tablet). Does not touch the tablet and needs no root.
# There is no password: root is locked, you log in with an SSH key or from the USB serial port.
#   SSH_KEY=~/.ssh/other.pub  public key to install (default: private/authorized_keys)
#   TIMEZONE=Europe/Rome      default UTC
#   EXTRA_PACKAGES="htop vim" more Alpine packages
. "$(dirname "$0")/common.sh"
if [ "$(id -u)" != 0 ]; then
	need unshare newuidmap
	# user namespace with all the IDs mapped: files get the right owners without sudo
	exec unshare --map-root-user --map-auto "$0" "$@"
fi
KEY=${SSH_KEY:-$PRIVATE/authorized_keys}; TIMEZONE=${TIMEZONE:-UTC}; H=mt101
[ -s "$KEY" ] || die "no SSH public key: mkdir -p private; cp ~/.ssh/id_ed25519.pub private/authorized_keys"
! grep -q 'PRIVATE KEY' "$KEY" || die "$KEY is a PRIVATE key: use the .pub file"
[ -x "$APK" ] || die "run scripts/fetch-sources.sh first"
[ -d "$WORK/modules/lib/modules" ] || die "run scripts/build-kernel.sh first"
find_llvm; [ "$LLVM" = 1 ] && CLANG=clang || CLANG=clang$LLVM
umask 022; mkdir -p "$OUT"; R=$WORK/rootfs; rm -rf --one-file-system "$R"
PKG="alpine-base openrc busybox-openrc busybox-extras eudev udev-init-scripts-openrc kmod dbus iwd iwd-openrc iw
 bluez bluez-openrc bluez-btmgmt openresolv wireless-regdb linux-firmware-rtlwifi linux-firmware-rtl_bt
 openssh-server openssh-server-common-openrc openssh-sftp-server tzdata ca-certificates e2fsprogs e2fsprogs-extra
 zram-init zram-init-openrc i2c-tools evtest alsa-utils v4l-utils"
"$APK" --root "$R" --initdb --arch armv7 --keys-dir "$ROOT/keys/alpine" \
	-X "$ALPINE_MIRROR/$ALPINE/main" -X "$ALPINE_MIRROR/$ALPINE/community" --update-cache add $PKG ${EXTRA_PACKAGES:-}
printf '%s\n' "https://dl-cdn.alpinelinux.org/alpine/$ALPINE/main" "https://dl-cdn.alpinelinux.org/alpine/$ALPINE/community" > "$R/etc/apk/repositories"

echo $H > "$R/etc/hostname"
printf '127.0.0.1\tlocalhost %s\n' $H > "$R/etc/hosts"
# Bluetooth name (by default BlueZ calls itself "BlueZ <version>")
sed -i "s/^#Name = BlueZ\$/Name = $H/" "$R/etc/bluetooth/main.conf"
grep -qx "Name = $H" "$R/etc/bluetooth/main.conf" || die "cannot set the Bluetooth name in main.conf"
[ -e "$R/usr/share/zoneinfo/$TIMEZONE" ] || die "unknown time zone: $TIMEZONE"
ln -sf "/usr/share/zoneinfo/$TIMEZONE" "$R/etc/localtime"; echo "$TIMEZONE" > "$R/etc/timezone"
cp -r "$ROOT"/rootfs/. "$R/"
chmod 755 "$R"/etc/init.d/{audio-levels,battery-level,link-watch,usb-dhcp} "$R"/usr/local/sbin/* "$R"/usr/local/bin/*
printf 'uhid\n' >> "$R/etc/modules"     # Bluetooth LE keyboards and remotes
# restart with a reason (loader, recovery): plain "reboot" does not pass it to the kernel
"$CLANG" --target=armv7a-linux-gnueabihf -marm -Os -ffreestanding -fno-stack-protector -fno-builtin \
	-nostdlib -static -fuse-ld=lld -Wall -Wextra -Werror -s -o "$R/usr/local/sbin/reboot-mode" "$ROOT/src/reboot-mode.c"
mkdir -p "$R/root/.ssh"; chmod 700 "$R/root" "$R/root/.ssh"
install -m600 "$KEY" "$R/root/.ssh/authorized_keys"
mkdir -p "$R/lib/modules"; cp -r "$WORK"/modules/lib/modules/. "$R/lib/modules/"
mkdir -p "$R/var/lib/iwd"; chmod 700 "$R/var/lib/iwd"   # Wi-Fi networks, saved by iwctl
rm -f "$R/etc/machine-id" "$R"/etc/ssh/ssh_host_*       # created on first boot

env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin HOME=/root /usr/sbin/chroot "$R" /bin/sh -e <<'C' || die "cannot run armv7 programs: install qemu-user-static and binfmt-support"
sed -i 's/^root:[^:]*:/root:*:/' /etc/shadow
for s in devfs dmesg udev udev-trigger; do rc-update -q add $s sysinit; done
for s in modules hwclock hostname bootmisc sysctl networking loopback syslog; do rc-update -q add $s boot; done
for s in dbus iwd bluetooth sshd ntpd zram-init usb-dhcp audio-levels battery-level link-watch; do rc-update -q add $s default; done
for s in mount-ro killprocs savecache; do rc-update -q add $s shutdown; done
C
rm -rf "$R"/var/cache/apk/* "$R/var/log/apk.log"
rm -f "$R/dev/null"	# a regular file left by the build, not a device
(cd "$R" && find . -xdev -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum) > "$OUT/rootfs.sha256"
tar -C "$R" --numeric-owner -czf "$OUT/rootfs.tar.gz" .
echo "Alpine $(cat "$R/etc/alpine-release"), $(du -sh "$R" | cut -f1)"; ls -l "$OUT/rootfs.tar.gz"
echo "This archive contains YOUR SSH key: do not share it."

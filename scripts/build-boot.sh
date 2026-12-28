#!/bin/bash
# Initramfs + kernel = out/boot.img (Rockchip loader format). Run it after build-rootfs.sh, which
# has the programs for the initramfs. Does not touch the tablet.
. "$(dirname "$0")/common.sh"
if [ "$(id -u)" != 0 ]; then exec unshare --map-root-user --map-auto "$0" "$@"; fi
need python3 cpio xz readelf
[ -e "$KBUILD/.config" ] || die "run scripts/build-kernel.sh first"
find_llvm
R=$WORK/rootfs; I=$WORK/initramfs; [ -x "$R/bin/busybox" ] || die "run scripts/build-rootfs.sh first"
rm -rf "$I"; mkdir -p "$I"/{bin,sbin,usr/bin,usr/sbin,lib,etc,dev,proc,sys,run,tmp}
for x in $(cd "$ROOT" && python3 "$ROOT/scripts/elf-deps.py" "$R" bin/busybox bin/busybox-extras sbin/e2fsck sbin/mke2fs); do
	mkdir -p "$I/$(dirname "$x")"; cp -a "$R/$x" "$I/$x"
done
cp "$R/etc/mke2fs.conf" "$ROOT/rootfs/etc/udhcpd.conf" "$I/etc/"
# the names of the busybox programs
env -i /usr/sbin/chroot "$R" /bin/busybox --list-full | while read -r a; do
	[ -e "$I/$a" ] || { mkdir -p "$I/$(dirname "$a")"; ln -s /bin/busybox "$I/$a"; }; done
for a in usr/sbin/telnetd usr/bin/tcpsvd usr/sbin/udhcpd; do ln -sf /bin/busybox-extras "$I/$a"; done
cp "$(find "$WORK/modules" -name rk30_ftl.ko)" "$I/lib/"
cp "$R/usr/local/sbin/reboot-mode" "$I/sbin/"
install -m755 "$ROOT/initramfs/init" "$I/init"
(cd "$I" && find . | LC_ALL=C sort | cpio -o -H newc -R 0:0 --reproducible --quiet) | xz --check=crc32 --arm --lzma2=preset=9e -T1 > "$WORK/initramfs.cpio.xz"
RD=$(stat -c %s "$WORK/initramfs.cpio.xz")
# fixed command line: where the loader puts the initramfs and its exact size
CMD=$(sed -n 's/^CONFIG_CMDLINE="\(.*\)"$/\1/p' "$ROOT/config/mt101.config")
"$KERNEL/scripts/config" --file "$KBUILD/.config" --set-str CMDLINE "$CMD initrd=0x62000000,$(printf '0x%x' "$RD")"
km olddefconfig; km zImage
cat "$KBUILD/arch/arm/boot/zImage" "$KBUILD/arch/arm/boot/dts/$DTB" > "$WORK/zImage-dtb"
# the loader itself is in RAM at 0x60E00000
[ "$(stat -c %s "$WORK/zImage-dtb")" -le 10403840 ] || die "the kernel is too large for the loader"
mkdir -p "$OUT"; python3 "$ROOT/scripts/mkbootimg.py" --kernel "$WORK/zImage-dtb" --ramdisk "$WORK/initramfs.cpio.xz" -o "$OUT/boot.img"
[ "$(stat -c %s "$OUT/boot.img")" -le $BOOT_BYTES ] || die "boot.img is larger than the partition"
echo "kernel $(stat -c %s "$WORK/zImage-dtb") bytes, initramfs $RD bytes"; ls -l "$OUT/boot.img"

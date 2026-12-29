#!/bin/bash
# Write a kernel with the Rockchip loader (USB cable, rkdeveloptool with sudo) and read it back twice.
#   flash-boot.sh                    out/boot.img in the partition boot
#   flash-boot.sh --recovery FILE    FILE in the partition recovery
#   flash-boot.sh --boot FILE        another image in boot (for example private/backup/boot.img: Android)
#   NO_REBOOT=1                      stay in the loader afterwards
# The loader needs whole 4 MiB blocks without holes: the image is always padded to the whole partition.
. "$(dirname "$0")/common.sh"
need rkdeveloptool sudo
# without a backup there is no way back: NO_BACKUP=1 only if you have it somewhere else
[ -s "$PRIVATE/backup/SHA256SUMS" ] || [ "${NO_BACKUP:-0}" = 1 ] || die "no backup: run scripts/backup-nand.sh first"
S=$BOOT_SECTOR N=boot F=$OUT/boot.img
case ${1:-} in
	--recovery) S=$RECOVERY_SECTOR N=recovery F=${2:?file} ;;
	--boot) F=${2:?file} ;;
	"") ;;
	*) die "see the comments at the start of this script" ;;
esac
[ -s "$F" ] || die "$F is missing: build it first"
[ "$(stat -c %s "$F")" -le $BOOT_BYTES ] || die "$F is larger than the partition"
mkdir -p "$WORK"; D=$(mktemp -d "$WORK/flash-XXXXXX"); trap 'rm -rf "$D"' EXIT
cp "$F" "$D/img"; chmod 644 "$D/img"; truncate -s $BOOT_BYTES "$D/img"
bash "$ROOT/scripts/to-loader.sh"
sudo rkdeveloptool write "$S" "$D/img" >"$D/log" 2>&1 || { tail -n3 "$D/log" >&2; die "$N: write failed. The tablet is still in the loader, run this again"; }
for k in 1 2; do
	sudo rkdeveloptool read "$S" $BOOT_BYTES "$D/back" >/dev/null 2>&1; sudo chown "$(id -u)" "$D/back"
	cmp "$D/img" "$D/back" || die "$N does not match: the tablet is still in the loader, run this again"
	rm -f "$D/back"
done
echo "$N written and read back twice: identical"
[ "${NO_REBOOT:-0}" = 1 ] || { sudo rkdeveloptool reboot >/dev/null; echo "tablet restarted"; }

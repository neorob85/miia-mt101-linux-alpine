#!/bin/bash
# Copy the partitions that matter to private/backup, with the Rockchip loader (USB cable). READ ONLY.
# Each one is read twice and compared. Also checks that the partitions are where our scripts expect them.
# The internal storage "user" (your files), system, cache and userdata are NOT saved.
#   SYSTEM=1     also Android's system partition (800 MiB)
#   NO_REBOOT=1  stay in the loader afterwards
. "$(dirname "$0")/common.sh"
need rkdeveloptool sudo cmp
umask 077
DEST=$PRIVATE/backup
[ ! -e "$DEST" ] || die "$DEST already exists: rename it if you want a new backup"
mkdir -p "$PRIVATE"; D=$(mktemp -d "$PRIVATE/backup-XXXXXX"); trap 'e=$?; rm -rf "$D"; [ $e = 0 ] || echo "nothing was written; to restart the tablet: sudo rkdeveloptool reboot" >&2' EXIT
"$ROOT/scripts/to-loader.sh"

save() { # name first-sector MiB
	local f=$D/$1.img k
	echo "  $1 ($3 MiB)"
	for k in "$f" "$f.again"; do
		sudo rkdeveloptool read "$2" $(($3 * 1048576)) "$k" >"$D/log" 2>&1 || { tail -n3 "$D/log" >&2; die "$1: cannot read it"; }
		sudo chown "$(id -u):$(id -g)" "$k"
		[ "$(stat -c%s "$k")" = $(($3 * 1048576)) ] || die "$1: wrong size. Check the cable and try again"
	done
	cmp -s "$f" "$f.again" || die "$1: the two reads differ. Try again"
	rm "$f.again" "$D/log"
}
save parameter 0 4
# there are several copies. Awk reads to the end: with "head" or "grep -m1" the pipe breaks and pipefail reports an error
P=$(tr -d '\0\r' < "$D/parameter.img" | grep -a -o 'mtdparts=rk29xxnand:[^ ]*' | awk 'NR == 1') || P=
[ "${P#mtdparts=rk29xxnand:}" = "$MTDPARTS" ] || die "this tablet has other partitions: do not use these scripts on it.
found:    ${P:-nothing}
expected: mtdparts=rk29xxnand:$MTDPARTS"
save misc 0x2000 4
save kernel 0x4000 8
save boot 0x8000 16
save recovery 0x10000 16
save backup 0x18000 384
[ "${SYSTEM:-0}" != 1 ] || save system 0x51A000 800
(cd "$D" && sha256sum ./*.img > SHA256SUMS)
mv "$D" "$DEST"
echo "BACKUP OK in $DEST. Copy it somewhere safe and keep it private."
[ "${NO_REBOOT:-0}" = 1 ] || { sudo rkdeveloptool reboot >/dev/null; echo "tablet restarted"; }

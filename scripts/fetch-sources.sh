#!/bin/bash
# Download the kernel, apply our patches, download Alpine's package tool. Does not touch the tablet.
. "$(dirname "$0")/common.sh"
need curl sha256sum tar xz patch
[ "$(uname -m)" = x86_64 ] || die "these scripts expect an x86_64 PC"
mkdir -p "$WORK"
get() { # URL file sha256
	if ! echo "$3  $2" | sha256sum -c --status 2>/dev/null; then
		curl -fL --progress-bar -o "$2.part" "$1"
		echo "$3  $2.part" | sha256sum -c --status || die "wrong checksum: $1"
		mv "$2.part" "$2"
	fi
}
echo "== Linux $KERNEL_VERSION (about 150 MB)"
get "$KERNEL_URL" "$WORK/linux-$KERNEL_VERSION.tar.xz" "$KERNEL_SHA256"
SUM=$(cat "$ROOT"/patches/*.patch | sha256sum | cut -d' ' -f1)
if [ "$(cat "$KERNEL/.mt101-patched" 2>/dev/null || true)" = "$SUM" ]; then
	echo "patches already applied"
else
	# from the clean sources: the tree may have an older version of the patches
	rm -rf "$KERNEL"; tar -C "$WORK" -xf "$WORK/linux-$KERNEL_VERSION.tar.xz"
	for p in "$ROOT"/patches/*.patch; do echo "  $(basename "$p")"; patch -d "$KERNEL" -p1 -s --no-backup-if-mismatch < "$p"; done
	echo "$SUM" > "$KERNEL/.mt101-patched"
fi
get "$APK_URL" "$APK" "$APK_SHA256"; chmod 755 "$APK"
echo "sources ready in $WORK"

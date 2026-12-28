#!/bin/bash
# Build the kernel modules and the device tree (work/modules). The final kernel is linked by
# build-boot.sh, because its fixed command line contains the size of the initramfs.
# Does not touch the tablet.
. "$(dirname "$0")/common.sh"
need make bc bison flex depmod python3
[ -e "$KERNEL/.mt101-patched" ] || die "run scripts/fetch-sources.sh first"
find_llvm
mkdir -p "$KBUILD"
echo "== configuration"
km allnoconfig >/dev/null
(cd "$KERNEL" && ARCH=arm LLVM="$LLVM" scripts/kconfig/merge_config.sh -m -O "$KBUILD" "$KBUILD/.config" "$ROOT/config/mt101.config" >/dev/null)
km olddefconfig
# every option of our file must be in the result
bad=$(grep -vE '^#|^$' "$ROOT/config/mt101.config" | while read -r l; do grep -qxF -- "$l" "$KBUILD/.config" || echo "$l"; done)
[ -z "$bad" ] || die "kernel options not applied: $bad"
echo "== kernel (it takes a while)"
km modules zImage "$DTB"
rm -rf "$WORK/modules"
km INSTALL_MOD_PATH="$WORK/modules" INSTALL_MOD_STRIP=1 modules_install
rm -f "$WORK"/modules/lib/modules/*/{build,source}
echo "kernel $(cat "$KBUILD/include/config/kernel.release")"

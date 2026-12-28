# Shared settings, sourced by the other scripts.
set -euo pipefail
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
WORK=$ROOT/work OUT=$ROOT/out PRIVATE=$ROOT/private
PATH=$PATH:/usr/sbin:/sbin

KERNEL_VERSION=7.2.9
KERNEL_URL=https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-$KERNEL_VERSION.tar.xz
KERNEL_SHA256=b4c5dfbe51a364a6c7f03869200f88c8e1f77403539005f14b7fc6bc91b8d8ba
KERNEL=$WORK/linux-$KERNEL_VERSION
KBUILD=$WORK/kernel-build
DTB=rockchip/rk3066a-miia-mt101.dtb

ALPINE=v3.25
ALPINE_MIRROR=${ALPINE_MIRROR:-https://dl-cdn.alpinelinux.org/alpine}
APK=$WORK/apk.static
APK_URL=https://gitlab.alpinelinux.org/api/v4/projects/5/packages/generic/v3.0.14/x86_64/apk.static
APK_SHA256=902685f072ab0f410e0755e7523566d3e7f9959c34c19b5ea98742c1b59d9bd4

# NAND partitions, in 512-byte sectors: Rockchip's "parameter", the same as with Android
MTDPARTS='0x00002000@0x00002000(misc),0x00004000@0x00004000(kernel),0x00008000@0x00008000(boot),0x00008000@0x00010000(recovery),0x000C0000@0x00018000(backup),0x00040000@0x000D8000(cache),0x00400000@0x00118000(userdata),0x00002000@0x00518000(kpanic),0x00190000@0x0051A000(system),-@0x006AA000(user)'
BOOT_SECTOR=0x8000 RECOVERY_SECTOR=0x10000
BOOT_BYTES=16777216                       # boot and recovery, 16 MiB each
USB_IP=172.16.42.1                        # the tablet, on the USB network
TABLET_IP=${TABLET_IP:-$USB_IP}           # set it to use Wi-Fi with ssh.sh

die() { echo "error: $*" >&2; exit 1; }
need() { local c; for c; do command -v "$c" >/dev/null || die "missing program: $c (see docs/INSTALL.md, step 1)"; done; }

# Debian names the LLVM tools llvm-ar-19 and so on: use the same version as clang
find_llvm() {
	need clang ld.lld
	if [ -z "${LLVM:-}" ]; then
		if command -v llvm-ar >/dev/null; then LLVM=1; else LLVM=-$(clang -dumpversion | cut -d. -f1); fi
	fi
	[ "$LLVM" = 1 ] || need "llvm-ar$LLVM" "clang$LLVM" "ld.lld$LLVM"
	export KBUILD_BUILD_USER=build KBUILD_BUILD_HOST=mt101   # do not put your user and PC names in the kernel
}
km() { make -s -C "$KERNEL" O="$KBUILD" ARCH=arm LLVM="$LLVM" LOCALVERSION= -j"$(nproc)" "$@"; }

# one command on the rescue shell (USB cable only, port 5000)
rescue() { printf '%s\n' "$*" | timeout "${T:-60}" nc -N "$USB_IP" 5000; }
# is the tablet in the Rockchip loader (USB 2207:300a)?
in_loader() { sudo rkdeveloptool list 2>/dev/null | grep -q Loader; }

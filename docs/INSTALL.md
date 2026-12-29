# Build and install, step by step

You need:

- a **Miia MT-101** with its power supply, charged to **at least 50%** (it does not charge from USB);
- a **USB data cable** in the normal USB port, not the OTG one. If the connection drops, try another cable first;
- an **x86_64 PC with Debian 13** (or a recent Ubuntu) and about 10 GB of free disk space.

> ⚠️ **Read the whole page before you start.** Installing erases the internal storage of Android (photos,
> downloads). Do not skip the backup: without it there is no way back to Android.

> **Status.** The whole guide was followed on a real tablet from a fresh clone: build, backup, kernel, Alpine, Wi-Fi.
> That tablet already ran Alpine: starting from Android was not tested with these scripts.
> In that test the tablet stopped answering **once**, during a 300 MB write, and had to start again; no data was
> lost apart from the file being written. The cause is not known. Seven more writes of the same size worked. Reports are welcome.

| Step | Tablet |
|---|---|
| 1–2. Prepare the PC, download the sources | not needed |
| 3–5. Build | not needed |
| 6. Back up | read only |
| 7. Install the kernel | writes `boot` |
| 8. Install Alpine | **erases `user`** |
| 9. First start | |

Run all the commands on the PC, from the directory of this repository, as a normal user. Some ask for your
`sudo` password.

## 1. Prepare the PC

```
sudo apt install git curl patch build-essential bc bison flex libssl-dev libelf-dev clang lld llvm \
  cpio xz-utils python3 kmod uidmap qemu-user-static binfmt-support \
  rkdeveloptool adb netcat-openbsd openssh-client
sudo usermod -aG plugdev,dialout "$USER"
```

Log out and back in, so that the new groups apply.

## 2. Download the sources

```
git clone https://github.com/neorob85/miia-mt101-linux-alpine.git
cd miia-mt101-linux-alpine
scripts/fetch-sources.sh
```

This downloads the official kernel, applies the patches and downloads Alpine's package tool. Every download is
checked against a fixed checksum.

## 3. Build the kernel

```
scripts/build-kernel.sh
```

It took 20 minutes on a PC with 4 cores.

## 4. Build Alpine

There are **no passwords**: you log in with an SSH key. If you have none, run `ssh-keygen -t ed25519`
first. Then copy the **public** key, the file ending in `.pub`:

```
mkdir -p private
cp ~/.ssh/id_ed25519.pub private/authorized_keys
TIMEZONE=Europe/London scripts/build-rootfs.sh
```

`TIMEZONE` is optional (default UTC). To add packages, for example for programs that use the GPU:
`EXTRA_PACKAGES="mesa-dri-gallium mesa-egl mesa-gles mesa-gbm" scripts/build-rootfs.sh`.
The result is `out/rootfs.tar.gz`.

## 5. Build the boot image

```
scripts/build-boot.sh
```

The result is `out/boot.img`, with the kernel and a small rescue system.

## 6. Back up

Save your files from Android first: photos and downloads are **not** in this backup.

Turn on *USB debugging* in Android's developer options, connect the cable and check that the tablet is there:

```
adb devices                     # must show one device
scripts/backup-nand.sh
```

The script restarts the tablet into the Rockchip loader (the screen may stay black), checks that the partitions are
the expected ones, copies `parameter`, `misc`, `kernel`, `boot`, `recovery` and `backup`, reading each one twice, and
restarts Android. With `SYSTEM=1` it also copies Android's `system` (800 MiB).

If it says that **this tablet has other partitions, stop here**: these scripts are not for it.

**Copy `private/backup` to another disk.**

## 7. Install the kernel

```
scripts/flash-boot.sh
```

It writes `boot`, reads it back twice and restarts the tablet. From now on Android does not start any more. The
tablet finds no Alpine and the screen says `RESCUE MODE`: this is right.

The PC gets an address on the USB network by itself. If it does not, look for the new interface with `ip link` and
run `sudo ip addr add 172.16.42.2/24 dev <interface>`. Then try:

```
scripts/rescue.sh 'uname -a'
```

## 8. Install Alpine

> ⚠️ **This erases the partition `user`**, the internal storage of Android.

```
scripts/install-alpine.sh
scripts/rescue.sh reboot
```

The script checks that the tablet is an MT-101, asks you to type `ERASE`, copies the system and checks every file on
the NAND.

> ⚠️ Do not format or repair anything from the recovery afterwards: it does not know this file system.

## 9. First start

After less than a minute:

```
scripts/ssh.sh
```

Connect the tablet to Wi-Fi, from its shell:

```
iwctl station wlan0 scan
iwctl station wlan0 get-networks
iwctl station wlan0 connect "Your network"
ip addr show wlan0
```

The network is remembered. From then on you can use `ssh root@<address>` over Wi-Fi. Alpine packages
are installed with `apk add`.

To pair a Bluetooth device, put it in pairing mode near the tablet and run `bluetoothctl`:

```
scan on
scan off                   # when the device appears
pair <address>
trust <address>            # so that it can reconnect by itself
connect <address>
```

Useful to know:

- `echo 60 > /sys/class/backlight/backlight/brightness` sets the brightness (0–255, 0 = off).
- `cat /sys/class/power_supply/battery/capacity` shows the battery percentage.
- `reboot-to rescue`, `reboot-to loader` and `reboot-to recovery` restart into the other modes.
- `poweroff` should turn it off (not tested; otherwise hold the power button). After a sudden power cut the next start takes longer.
- Anyone with a USB cable gets a **root shell without a password** on the serial port. To turn it off,
  remove the `usb-serial-shell` line from `/etc/inittab`. Rescue mode also has one.

## Updating the kernel

Build it, copy the modules to the running tablet, then write `boot`:

```
git pull && scripts/fetch-sources.sh && scripts/build-kernel.sh && scripts/build-boot.sh
tar -C work/modules --owner=0 --group=0 -cf - lib/modules | scripts/ssh.sh 'tar -C / -xf - && sync'
scripts/flash-boot.sh
```

`build-boot.sh` takes some programs from `work/rootfs`: if it is missing, run `build-rootfs.sh` again.

## If something goes wrong

| Problem | What to do |
|---|---|
| `adb devices` is empty in Android | other cable, the other USB port, USB debugging; log in again after step 1 |
| "the tablet did not enter the loader" | unplug the cable, plug it again and repeat the command |
| "`boot` does not match" | the tablet is still in the loader: run `flash-boot.sh` again |
| The tablet stays in the loader (`sudo rkdeveloptool list` shows `Loader`) | `boot` is not valid: run `flash-boot.sh` again |
| The screen says `RESCUE MODE` after step 8 | `scripts/rescue.sh dmesg` says why; then repeat step 8 |
| Rescue mode does not answer on the network | `scripts/serial.py 'dmesg \| tail'` uses the serial port |
| Black screen, nothing on USB | hold power until it turns off. Turn it on holding **volume down**: the recovery starts. If it has `adb`, as TWRP does, `scripts/flash-boot.sh` works from there |
| The recovery does not restart | `adb shell 'echo b > /proc/sysrq-trigger'` |
| No Wi-Fi | `dmesg \| grep rtl8xxxu` and `logread \| grep iwd` |
| SSH refuses the key | use the key you put in `private/authorized_keys`: `SSH_ID=~/.ssh/key scripts/ssh.sh` |

## Going back to Android

`system` and `userdata` are never changed, so only the kernel and the internal storage are missing:

```
scripts/flash-boot.sh --boot private/backup/boot.img
```

The internal storage `user` must then be formatted as FAT32 from Android. The procedure has **not been tested** after
installing Alpine. On the tablet of the tests `recovery` contained TWRP, not the original recovery: yours can be
different.

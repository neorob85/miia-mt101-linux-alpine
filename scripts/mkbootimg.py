#!/usr/bin/env python3
"""Make an Android boot.img (header v0) for the Rockchip loader of the RK3066.

Addresses of the RK30 loader (the same as the original Android): base 0x60400000, kernel at 0x60408000,
ramdisk at 0x62000000, tags at 0x60088000, 16 KiB pages.

The RK30 loader (FlashBoot 1.20-1.32) checks the id and computes it differently from AOSP: after kernel,
ramdisk, second and their sizes it adds tags_addr, page_size, the two unused fields, name and cmdline. With
the AOSP SHA1 it prints "SHA ERROR!" and stays in rockusb mode. The loader itself is in RAM at
0x60E00000-0x61000000: the kernel, loaded at 0x60408000, must not reach it, so it can be at most
0x60E00000 - 0x60408000 = 10 403 840 bytes.

usage: mkbootimg.py --kernel zImage-dtb --ramdisk initramfs.cpio.xz [--cmdline ...] -o boot.img
"""
import argparse, hashlib, os, struct

p = argparse.ArgumentParser()
p.add_argument('--kernel', required=True)
p.add_argument('--ramdisk', required=True)
p.add_argument('--cmdline', default='')
p.add_argument('--name', default='mt101')
p.add_argument('--pagesize', type=int, default=16384)
p.add_argument('--sha', choices=('rockchip', 'aosp'), default='rockchip')
p.add_argument('-o', '--output', required=True)
a = p.parse_args()

BASE = 0x60400000
kernel = open(a.kernel, 'rb').read()
ramdisk = open(a.ramdisk, 'rb').read()
# The loader writes initrd= in its own cmdline with (size + 0x3ffff) & ~0xffff: the only limit for the
# ramdisk is the 16 MiB of the partition.

cmd = a.cmdline.encode()
if len(cmd) > 511:
    raise SystemExit('cmdline too long')
KADDR, RADDR, LOADER = BASE + 0x8000, BASE + 0x1c00000, 0x60E00000
if KADDR + len(kernel) > LOADER:
    raise SystemExit('kernel of %d bytes: from 0x%x it goes over 0x%x, where the loader is (maximum %d)'
                     % (len(kernel), KADDR, LOADER, LOADER - KADDR))

fields = struct.pack('<10I', len(kernel), KADDR, len(ramdisk), RADDR, 0, BASE + 0xf00000,
                    BASE - 0x378000,          # tags 0x60088000
                    a.pagesize, 0, 0)
name = a.name.encode().ljust(16, b'\0')
cmd512 = cmd.ljust(512, b'\0')
sha = hashlib.sha1()
for blob in (kernel, ramdisk, b''):
    sha.update(blob)
    sha.update(struct.pack('<I', len(blob)))
if a.sha == 'rockchip':
    sha.update(fields[24:40])                  # tags_addr, page_size, unused[2]
    sha.update(name)
    sha.update(cmd512)

hdr = b'ANDROID!' + fields + name + cmd512 + sha.digest().ljust(32, b'\0') + b'\0' * 1024

def pad(b):
    return b + b'\0' * (-len(b) % a.pagesize)

with open(a.output, 'wb') as f:
    f.write(pad(hdr)); f.write(pad(kernel)); f.write(pad(ramdisk))
tot = a.pagesize + sum(-(-len(x) // a.pagesize) * a.pagesize for x in (kernel, ramdisk))
if tot > 16 << 20:
    os.remove(a.output)
    raise SystemExit('boot.img of %d bytes: larger than the 16 MiB partition' % tot)
print('%s: kernel %d, ramdisk %d, id %s (%s)' % (a.output, len(kernel), len(ramdisk), sha.hexdigest(), a.sha))

/* Reads and writes registers of the RTL8723AU while the kernel driver is running (USB vendor requests on
 * endpoint 0, no claim needed). rtlreg /dev/bus/usb/BBB/DDD ADDR[.1|.2|.4][=VALUE] ... (hex) */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <linux/usbdevice_fs.h>
int main(int c, char **v)
{
	int fd = c > 2 ? open(v[1], O_RDWR) : -1;
	if (fd < 0) { perror("open"); return 1; }
	for (int i = 2; i < c; i++) {
		char *e; uint32_t d = 0; int len = 4; unsigned a = strtoul(v[i], &e, 16);
		if (*e == '.') len = strtoul(e + 1, &e, 10);
		struct usbdevfs_ctrltransfer t = { 0xc0, 5, a, 0, len, 1000, &d };
		if (*e == '=') { t.bRequestType = 0x40; d = strtoul(e + 1, 0, 16); }
		if (ioctl(fd, USBDEVFS_CONTROL, &t) < 0) { perror(v[i]); return 1; }
		printf("%s%03x=%0*x ", t.bRequestType == 0x40 ? "W" : "", a, len * 2, d);
	}
	puts(""); return 0;
}

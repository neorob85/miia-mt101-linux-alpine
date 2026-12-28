/*
 * reboot-mode MODE: restarts and passes MODE to the kernel (reboot(LINUX_REBOOT_CMD_RESTART2, MODE)).
 * The "reboot" of busybox does not: the kernel gets a restart without a reason, and syscon-reboot-mode
 * writes BOOT_NORMAL in the PMU register that the loader reads (0x20004040).
 * MODE: normal, recovery, loader (rockusb), bootloader. Used by /usr/local/sbin/reboot-to, which stops the
 * services first. No C library, only ARM EABI system calls (sync 36, reboot 88, write 4, exit 1): the
 * same program runs in Alpine, in the initramfs and in TWRP.
 */
#define NR_EXIT		1
#define NR_WRITE	4
#define NR_SYNC		36
#define NR_REBOOT	88

static long sc(long n, long a, long b, long c, long d)
{
	register long r0 __asm__("r0") = a;
	register long r1 __asm__("r1") = b;
	register long r2 __asm__("r2") = c;
	register long r3 __asm__("r3") = d;
	register long r7 __asm__("r7") = n;

	__asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r7) : "memory");
	return r0;
}

static long len(const char *s) { long n = 0; while (s[n]) n++; return n; }

static void say(const char *s) { sc(NR_WRITE, 2, (long)s, len(s), 0); }

static int same(const char *a, const char *b)
{
	while (*a && *a == *b) a++, b++;
	return *a == *b;
}

__attribute__((used)) void start(long *sp)
{
	static const char *const ok[] = { "normal", "recovery", "loader", "bootloader" };
	char **argv = (char **)(sp + 1);
	unsigned int i;

	if (sp[0] == 2)
		for (i = 0; i < sizeof(ok) / sizeof(ok[0]); i++)
			if (same(argv[1], ok[i])) {
				sc(NR_SYNC, 0, 0, 0, 0);
				/* LINUX_REBOOT_MAGIC1, MAGIC2, LINUX_REBOOT_CMD_RESTART2 */
				sc(NR_REBOOT, 0xfee1dead, 672274793, 0xa1b2c3d4, (long)argv[1]);
				say("reboot-mode: restart failed (are you root?)\n");
				sc(NR_EXIT, 1, 0, 0, 0);
			}
	say("usage: reboot-mode normal|recovery|loader|bootloader\n");
	sc(NR_EXIT, 2, 0, 0, 0);
}

/* entry point: argc and argv are on the stack */
__asm__(".text\n.global _start\n.type _start,%function\n_start:\n\tmov r0, sp\n\tbl start\n");

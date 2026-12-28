/*
 * sim_flash.h: fake NAND in place of the controller, at the level of FTL sectors.
 * It checks the rules of the NAND: no programming twice without an erase, pages of a block in
 * increasing order, no writes in the protected areas.
 */
struct simflash {
	u32 nsec, spp, spb;
	u8 *data;
	u16 *tag;
	u8 *prog;		/* per FTL page */
	u32 *next;		/* per block: first page that can be programmed */
	u64 nprog, nerase, nread;
	long fail_at;		/* program error at the n-th page (0 = never) */
};
extern struct simflash SF;

static void sim_die(const char *what, u32 v)
{
	fprintf(stderr, "NAND RULE BROKEN: %s 0x%x\n", what, v);
	abort();
}

static int flash_read(struct rkftl *f, u32 sec, unsigned int n, void *data, u16 *tags)
{
	u8 *d = data;
	u32 i;

	(void)f;
	if ((u64)sec + n > SF.nsec)
		sim_die("read outside the NAND", sec);
	SF.nread += n;
	for (i = 0; i < n; i++) {
		u32 s = sec + i;
		bool p = SF.prog[s / SF.spp];

		if (d)
			memcpy(d + i * 512, p ? SF.data + (size_t)s * 512 : (u8[512]){ [0 ... 511] = 0xff }, 512);
		if (tags)
			tags[i] = p ? SF.tag[s] : 0xffff;
	}
	return 0;
}

static bool flash_protected(struct rkftl *f, u32 sec)
{
	if (sec < g32(f, GI_SPB) * g8(f, GI_DIES) * g16(f, GI_SYSBLK))
		return true;
	if (f->wr_magic)
		return false;
	if (g16(f, GI_SYSBLK) < 3)
		return true;
	return sec <= f->sys_prot_addr;
}

static int flash_erase(struct rkftl *f, u32 sec)
{
	u32 b = SF.spb, blk = sec / b;

	if (sec % b || sec >= SF.nsec)
		sim_die("erase not aligned", sec);
	if (flash_protected(f, sec))
		sim_die("erase in the protected area, block", blk);
	memset(SF.data + (size_t)sec * 512, 0xff, (size_t)b * 512);
	memset(SF.tag + sec, 0xff, b * 2);
	memset(SF.prog + sec / SF.spp, 0, b / SF.spp);
	SF.next[blk] = 0;
	SF.nerase++;
	return 0;
}

static int flash_prog(struct rkftl *f, u32 sec, const u8 *data, const u16 *tags)
{
	u32 p = SF.spp, pg = sec / p, blk = sec / SF.spb, i;

	if (sec % p || sec >= SF.nsec)
		sim_die("program not aligned", sec);
	if (flash_protected(f, sec))
		sim_die("program in the protected area, sector", sec);
	if (SF.prog[pg])
		sim_die("page programmed twice without an erase, sector", sec);
	if (pg % (SF.spb / p) < SF.next[blk])
		sim_die("page programmed out of order in the block, sector", sec);
	if (SF.fail_at && (long)++SF.nprog == SF.fail_at)
		return -EIO;
	if (!SF.fail_at)
		SF.nprog++;
	for (i = 0; i < p; i++) {
		if (data)
			memcpy(SF.data + (size_t)(sec + i) * 512, data + i * 512, 512);
		else
			memset(SF.data + (size_t)(sec + i) * 512, 0xff, 512);
		SF.tag[sec + i] = tags ? tags[i] : 0xffff;
	}
	SF.prog[pg] = 1;
	SF.next[blk] = pg % (SF.spb / p) + 1;
	f->pagebuf_addr = ~0u;
	return 0;
}

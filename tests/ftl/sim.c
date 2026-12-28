/*
 * sim.c: test of the FTL part of rk30_ftl.c on a fake NAND (sim_flash.h). See README.md.
 *
 *   ./sim [seed] [operations]              random writes, reads and clean restarts
 *   ./sim [seed] [operations] [n]          error at the n-th page programmed after the start (fail-stop)
 *   ./sim [seed] [operations] [n] cut      power cut at the n-th page programmed: start again from the
 *     NAND (tables rebuilt from the tags, closed right away), check all the data and go on with the
 *     remaining operations (with more cuts every n pages)
 *
 * Creates an empty FTL in the format of the original (small: blocks of 16 pages, to fill them often),
 * then random writes and reads compared with a model in RAM. Every now and then it saves the tables
 * (FtlClose), loads everything from the NAND as at a restart, and checks that every physical block is
 * used only once (data, exchange, free queue or tables).
 */
#include "shim.h"

int sim_verbose;
unsigned long jiffies = 12345;
#include "ftl_extracted.c"

struct simflash SF;

#ifndef PHYSBLK
#define PHYSBLK		300
#define LOGBLK		220
#endif
#define SYSBLK		4	/* blocks of the IDBlock */
#define SPP		32
#define SPB		512
#define BBT0		4
#define BBT1		5
#define SNAPBLK		6
#define MAPBLK0		7
#define DATA0		8
#define SYS_END_LBLK	10	/* end of "backup": the first 10 logical blocks */

static u8 *ref;
static u64 total;
static struct device dev = { "sim" };

static u32 rnd(void)
{
	static u64 x = 88172645463325252ull;

	x ^= x << 13;
	x ^= x >> 7;
	x ^= x << 17;
	return x;
}

static void sim_geometry(struct rkftl *f)
{
	memset(f->gi, 0, sizeof(f->gi));
	sg32(f, GI_VER, 6);
	sg8(f, GI_PLANES, 2);
	sg8(f, GI_LARGE, 1);
	sg8(f, GI_DIES, 1);
	sg8(f, GI_ECC, 40);
	sg8(f, GI_SPP, SPP);
	sg8(f, GI_SPP_PHYS, SPP / 2);
	sg32(f, GI_SPB, SPB);
	sg32(f, GI_SPB_PHYS, SPB / 2);
	sg32(f, GI_TOTAL, PHYSBLK * SPB);
	sg32(f, GI_CSCAP, PHYSBLK * SPB);
	sg16(f, GI_SYSBLK, SYSBLK);
}

static struct rkftl *sim_new(void)
{
	struct rkftl *f = calloc(1, sizeof(*f));
	int k;

	f->dev = &dev;
	f->pagebuf = malloc(MAX_SPP_PHYS * 512);
	f->bounce = malloc(MAX_SPP * 512);
	f->xmap = malloc(0x8000);
	f->pagebuf_addr = ~0u;
	sim_geometry(f);
	f->sys_prot_addr = g32(f, GI_SPB) * SYSBLK - 1;
	ftl_var_init(f);
	for (k = 0; k < NCACHE; k++) {
		f->cache[k].age = k;
		f->cache[k].data = malloc(SPP * 512);
	}
	return f;
}

static void sim_free(struct rkftl *f)
{
	int k;

	for (k = 0; k < NCACHE; k++)
		free(f->cache[k].data);
	free(f->map);
	free(f->xmap);
	free(f->pagebuf);
	free(f->bounce);
	free(f->ec);
	free(f->bbt_list);
	free(f->snap_tail);
	free(f->wbuf);
	free(f->cbuf);
	free(f->pbuf);
	free(f->reqbuf);
	free(f);
}

/* new FTL, as after GetRemapTbl of the original; then FtlClose writes it to the NAND */
static struct rkftl *sim_format(void)
{
	struct rkftl *f = sim_new();
	u16 t[MAX_SPP];
	u32 k, n;

	SF.spp = SPP;
	SF.spb = SPB;
	SF.nsec = PHYSBLK * SPB;
	SF.data = malloc((size_t)SF.nsec * 512);
	SF.tag = malloc(SF.nsec * 2);
	SF.prog = calloc(SF.nsec / SPP, 1);
	SF.next = calloc(PHYSBLK, 4);
	memset(SF.data, 0xff, (size_t)SF.nsec * 512);
	memset(SF.tag, 0xff, SF.nsec * 2);

	/* bad block table (empty) in blocks 4 and 5 */
	f->wr_magic = true;
	for (k = 0; k < 2; k++) {
		memset(f->bounce, 0xff, SPP * 512);
		tags_init(t);
		t[0] = TAG_BBT;
		t[1] = 0x0400;
		t[2] = LOGBLK;
		t[4] = BBT0;
		t[5] = BBT1;
		t[6] = 0xffff;
		t[7] = SNAPBLK;
		flash_erase(f, (BBT0 + k) * SPB);
		flash_prog(f, (BBT0 + k) * SPB, f->bounce, t);
	}
	f->wr_magic = false;

	/*
	 * as on the tablet every logical block has its tags: the system area written like the loader does
	 * (whole blocks, counter 0, t3 = ffff), the others with the first and the last page like
	 * ftl_remap_w (the rest counts as 0xff)
	 */
	for (k = 0; k < LOGBLK; k++) {
		u32 pg;

		flash_erase(f, (DATA0 + k) * SPB);
		for (pg = 0; pg < SPB; pg += SPP) {
			if (k >= SYS_END_LBLK && pg && pg != SPB - SPP)
				continue;
			memset(f->bounce, 0xff, SPP * 512);
			tags_init(t);
			t[0] = TAG_DATA;
			t[1] = 0;
			t[2] = k;
			t[3] = 0xffff;
			t[4] = DATA0 + k;
			t[6] = pg / SPP;
			t[7] = 1;
			flash_prog(f, (DATA0 + k) * SPB + pg, f->bounce, t);
		}
	}

	f->ftl[FI_INIT] = 1;
	sf16(f, FI_BBT_VER, 0x0400);
	sf16(f, FI_LOGBLK, LOGBLK);
	sf16(f, FI_LOGBLK_RAW, LOGBLK);
	sf16(f, FI_WL_ON, 1);
	sf16(f, FI_EC_MIN, 0xffff);
	sf16(f, FI_WL_THR, 0x40);
	sf16(f, FI_EC_N, PHYSBLK);
	sf16(f, FI_WL_NBLK, PHYSBLK);
	sf32(f, FI_QMODE, 1);
	sf16(f, FI_WL_BLK, 0xffff);
	sf16(f, FI_WL_END, 0xffff);
	sf16(f, FI_WL_PAGES, (SPP - 1 + (PHYSBLK >> 8)) / SPP);
	sf16(f, FI_LP_BLK, 0xffff);
	sf16(f, FI_XMAP_BLK, 0xffff);
	sf32(f, FI_CR_POS, ~0u);
	sf32(f, FI_CR_IDX, ~0u);
	for (k = 0; k < NXCHG; k++)
		f->ftl[xe(k, XE_AGE)] = k;
	memset(f->xmap, 0xff, 0x8000);
	for (k = DATA0 + LOGBLK, n = 0; k < PHYSBLK; k++, n++)
		q_set(f, n, k);
	sf16(f, FI_Q_CNT, n);
	sf16(f, FI_Q_TAIL, n);
	sf16(f, FI_MAP_NSLOT, 0x20);
	sf16(f, FI_MAP_BLK, MAPBLK0);
	sf16(f, FI_MAP_POS, SPB);	/* full: the first save moves to a new block */
	sf16(f, FI_SNAP_POS, 0);
	sf16(f, FI_CLEAN, 0);

	f->bbt_blk[0] = BBT0;
	f->bbt_blk[1] = BBT1;
	f->remap_blk = SNAPBLK;
	f->map_pages = (LOGBLK + 0x1ff) >> 9;
	f->map = calloc(f->map_pages, 0x400);
	for (k = 0; k < LOGBLK; k++)
		((__le16 *)f->map)[k] = DATA0 + k;
	for (k = 0; k < f->map_pages; k++)
		set_bit(k, f->map_dirty);
	f->ec_size = f16(f, FI_WL_PAGES) * SPP * 512;
	f->ec = calloc(1, f->ec_size);
	f->tables_ok = true;
	f->wbuf = malloc(SPP * 512);
	f->cbuf = malloc(SPP * 512);
	f->pbuf = malloc(SPP * 512);
	f->wr_enabled = true;
	if (ftl_save(f, true)) {
		fprintf(stderr, "formatting failed\n");
		exit(1);
	}
	sim_free(f);
	return NULL;
}

static bool sim_ro_ok;
static void verify_cut(struct rkftl *f);

/* like rkftl_probe: load from the NAND and enable writing */
static struct rkftl *sim_load(void)
{
	struct rkftl *f = sim_new();
	int ret;

	ret = ftl_get_bbt(f);
	if (!ret)
		ret = ftl_load_tables(f);
	if (ret) {
		fprintf(stderr, "loading failed: %d\n", ret);
		exit(1);
	}
	ret = ftl_write_init(f, SYS_END_LBLK * SPB);
	if (ret && f->rebuilt && sim_ro_ok) {
		/*
		 * power cut between the erase of the snapshot block and its first page: no configuration, the
		 * rebuild stays read-only. Accepted if the data are right.
		 */
		verify_cut(f);
		printf("ok: cut while the snapshot block was started again: read-only, data right\n");
		exit(0);
	}
	if (ret) {
		fprintf(stderr, "writing not enabled: %d\n", ret);
		exit(1);
	}
	if (f->rebuilt && ftl_rebuild_close(f)) {	/* like rkftl_probe */
		fprintf(stderr, "closing after the rebuild failed\n");
		exit(1);
	}
	return f;
}

static void verify(struct rkftl *f, u32 lba, u32 n, const char *why)
{
	static u8 buf[MAX_REQ_SECTORS * 512];
	u32 i;

	if (ftl_read(f, lba, n, buf)) {
		fprintf(stderr, "read (%s) failed at 0x%x+%u\n", why, lba, n);
		exit(1);
	}
	for (i = 0; i < n; i++) {
		if (memcmp(buf + i * 512, ref + (size_t)(lba + i) * 512, 512)) {
			fprintf(stderr, "DATA DIFFER (%s) at logical sector 0x%x\n", why, lba + i);
			exit(1);
		}
	}
}

static u8 *inflight_old, *inflight_new;
static u32 inflight_lba, inflight_n;

/* after a cut: in the interrupted write every sector can be old or new */
static void verify_cut(struct rkftl *f)
{
	static u8 buf[MAX_REQ_SECTORS * 512];
	u64 l;
	u32 i, n;

	for (l = 0; l < total; l += n) {
		n = MAX_REQ_SECTORS;
		if (ftl_read(f, l, n, buf)) {
			fprintf(stderr, "read after the cut failed at 0x%llx\n", l);
			exit(1);
		}
		for (i = 0; i < n; i++) {
			u64 s = l + i;
			const u8 *got = buf + i * 512;

			if (inflight_n && s >= inflight_lba && s < inflight_lba + inflight_n) {
				u32 k = s - inflight_lba;

				if (!memcmp(got, inflight_new + k * 512, 512))
					memcpy(ref + s * 512, got, 512);
				else if (memcmp(got, inflight_old + k * 512, 512)) {
					fprintf(stderr, "DATA DIFFER after the cut in the interrupted write, sector 0x%llx (read %02x%02x, old %02x%02x, new %02x%02x, write 0x%x+%u, physical %u)\n",
						s, got[0], got[1], inflight_old[k * 512], inflight_old[k * 512 + 1],
						inflight_new[k * 512], inflight_new[k * 512 + 1], inflight_lba, inflight_n,
						ftl_remap_blk(f, s / SPB));
					exit(1);
				}
				continue;
			}
			if (memcmp(got, ref + s * 512, 512)) {
				fprintf(stderr, "DATA DIFFER after the cut at logical sector 0x%llx (physical %u, read %02x%02x, expected %02x%02x)\n",
					s, ftl_remap_blk(f, s / SPB), got[0], got[1], ref[s * 512], ref[s * 512 + 1]);
				{
					u32 k;

					for (k = 0; k < PHYSBLK; k++)
						if ((SF.tag[k * SPB] >> 8) == 0xf2 && SF.tag[k * SPB + 2] == s / SPB)
							fprintf(stderr, "  candidate %u: cnt %04x:%04x t3 %u t6 %u\n", k,
								SF.tag[k * SPB], SF.tag[k * SPB + 1], SF.tag[k * SPB + 3],
								SF.tag[k * SPB + 6]);
					for (k = 0; k < PHYSBLK; k++) {
						u32 o;

						if ((SF.tag[k * SPB] >> 8) != 0xf1)
							continue;
						for (o = 0; o < SPB; o += SPP) {
							u16 *T = SF.tag + k * SPB + o;

							if (T[0] != 0xffff && (T[2] | (u32)T[3] << 16) == (s & ~(u64)(SPP - 1)))
								fprintf(stderr, "  cache: block %u (seq %04x:%04x) page %u seq %04x:%04x bitmap %08x, data %02x%02x\n",
									k, SF.tag[k * SPB], SF.tag[k * SPB + 1], o / SPP, T[0], T[1],
									T[4] | (u32)T[5] << 16,
									SF.data[((size_t)k * SPB + o + s % SPP) * 512],
									SF.data[((size_t)k * SPB + o + s % SPP) * 512 + 1]);
						}
					}
					if (getenv("SIMB")) {
						u32 x = atoi(getenv("SIMB")), j;

						for (j = 0; j < 8; j++)
							fprintf(stderr, " %04x", SF.tag[x * SPB + j]);
						fprintf(stderr, "  <- tags of page 0 of block %u\n", x);
						for (j = 0; j < SPB / SPP; j++)
							fprintf(stderr, " p%u:t6=%04x,t0=%04x,d=%02x%02x", j, SF.tag[x * SPB + j * SPP + 6],
								SF.tag[x * SPB + j * SPP],
								SF.data[((size_t)x * SPB + j * SPP + 0x1f) * 512],
								SF.data[((size_t)x * SPB + j * SPP + 0x1f) * 512 + 1]);
						fprintf(stderr, "\n");
					}
				}
				exit(1);
			}
		}
	}
}

static void verify_all(struct rkftl *f, const char *why)
{
	u64 l;

	for (l = 0; l < total; l += MAX_REQ_SECTORS)
		verify(f, l, MAX_REQ_SECTORS, why);
}

/* every physical block has only one use */
static void check_blocks(struct rkftl *f)
{
	static u8 use[PHYSBLK];
	u32 b = SPB, k, i, leaked = 0;
	u16 x;

#define MARK(blk, what) do { u32 _b = (blk); if (_b >= PHYSBLK) break; \
	if (use[_b]) { fprintf(stderr, "block %u used twice (%d and %s)\n", _b, use[_b], what); exit(1); } \
	use[_b] = __LINE__ % 200 + 1; } while (0)
	memset(use, 0, sizeof(use));
	for (k = 0; k < SYSBLK; k++)
		MARK(k, "idb");
	MARK(BBT0, "bbt");
	MARK(BBT1, "bbt");
	MARK(SNAPBLK, "snapshot");
	for (k = 0; k < LOGBLK; k++)
		if (ftl_remap_blk(f, k))
			MARK(ftl_remap_blk(f, k), "data");
	for (k = 0; k < NXCHG; k++)
		if (f->ftl[xe(k, XE_ACTIVE)])
			MARK(f32(f, xe(k, XE_OLD)) / b, "old exchange");
	for (i = 0; i < f16(f, FI_Q_CNT); i++)
		MARK(q_get(f, f16(f, FI_Q_HEAD) + i), "queue");
	MARK(f16(f, FI_MAP_BLK), "map");
	MARK(f16(f, FI_WL_BLK), "wl");
	MARK(f16(f, FI_XMAP_BLK), "xmap");
	MARK(f16(f, FI_LP_BLK), "log");
	for (k = 0; k < 16; k++)
		if (f16(f, FI_CR_BLK + 2 * k))
			MARK(f16(f, FI_CR_BLK + 2 * k), "cache ring");
	for (k = 0; k < PHYSBLK; k++)
		leaked += !use[k];
	/* blocks of the system area that become free do not go back to the queue (like the original) */
	if (leaked > SYS_END_LBLK + 2) {
		fprintf(stderr, "%u blocks lost:", leaked);
		for (k = 0; k < PHYSBLK; k++)
			if (!use[k])
				fprintf(stderr, " %u", k);
		fprintf(stderr, "\n");
		exit(1);
	}
	(void)x;
}

/*
 * After a program error: writing must stay stopped and the tables are not saved. The NAND keeps either
 * the mark "FTL open" (the tables will be rebuilt) or, if the error fell on the mark itself, the
 * previous closed snapshot, which must still be right.
 */
static int after_failure(struct rkftl *f, u32 lba, u32 n, const u8 *buf, long op)
{
	struct rkftl *g;

	if (ftl_write(f, lba, n, buf) != -EIO || !ftl_save(f, true)) {
		fprintf(stderr, "writing did not stop after the error\n");
		return 1;
	}
	rkftl_close(f, true);
	sim_free(f);
	g = sim_new();
	if (ftl_get_bbt(g)) {
		fprintf(stderr, "bad block table lost\n");
		return 1;
	}
	if (ftl_load_tables(g)) {
		fprintf(stderr, "tables not rebuilt after the error\n");
		return 1;
	}
	verify_cut(g);
	printf("ok: error at programmed page %ld (op %ld), writing stopped, %s\n", SF.fail_at, op,
	       g->rebuilt ? "tables rebuilt from the tags, data right" : "previous snapshot valid");
	sim_free(g);
	return 0;
}

/* power cut: no closing, start again from the NAND */
static struct rkftl *power_cut(struct rkftl *f, long every, u32 *cuts)
{
	sim_free(f);
	SF.fail_at = 0;
	sim_ro_ok = true;
	f = sim_load();
	sim_ro_ok = false;
	if (!f->rebuilt && sim_verbose)
		fprintf(stderr, "cut without an open FTL (before the first write)\n");
	check_blocks(f);
	verify_cut(f);
	inflight_n = 0;
	(*cuts)++;
	SF.fail_at = SF.nprog + every;
	return f;
}

int main(int argc, char **argv)
{
	unsigned long seed = argc > 1 ? strtoul(argv[1], NULL, 0) : 1;
	long nops = argc > 2 ? strtol(argv[2], NULL, 0) : 20000, op;
	struct rkftl *f;
	static u8 wbuf[MAX_REQ_SECTORS * 512];
	u32 i, saves = 0, reloads = 0, cuts = 0;
	bool with_cuts = argc > 4 && !strcmp(argv[4], "cut");
	long every = argc > 3 ? strtol(argv[3], NULL, 0) : 0;

	while (seed--)
		rnd();
	sim_verbose = getenv("SIMV") ? atoi(getenv("SIMV")) : 0;
	wr_param = true;
	debug = getenv("SIMD") ? 1 : 0;
	inflight_old = malloc(MAX_REQ_SECTORS * 512);
	inflight_new = malloc(MAX_REQ_SECTORS * 512);
	total = (u64)LOGBLK * SPB;
	ref = malloc(total * 512);
	memset(ref, 0xff, total * 512);

	sim_format();
	f = sim_load();
	check_blocks(f);
	verify_all(f, "after formatting");
	if (argc > 3)
		SF.fail_at = SF.nprog + strtol(argv[3], NULL, 0);

	for (op = 0; op < nops; op++) {
		u32 r = rnd() % 100, lba, n;

		if (r < 70) {
			/* write: small, whole pages or long */
			u32 kind = rnd() % 4;

			n = kind == 0 ? 1 + rnd() % 8 : kind == 1 ? SPP * (1 + rnd() % 8) : 1 + rnd() % MAX_REQ_SECTORS;
			lba = kind == 1 ? (rnd() % (total / SPP)) * SPP : rnd() % total;
			if (rnd() % 3 == 0)	/* hot area: to rewrite the same blocks often */
				lba = SYS_END_LBLK * SPB + rnd() % (8 * SPB);
			if (lba + n > total)
				n = total - lba;
			if (lba < SYS_END_LBLK * SPB) {	/* system area: must refuse */
				if (ftl_write(f, lba, n, wbuf) != -EPERM) {
					fprintf(stderr, "write in the system area accepted (op %ld)\n", op);
					return 1;
				}
				continue;
			}
			for (i = 0; i < n * 512; i++)
				wbuf[i] = rnd();
			memcpy(inflight_old, ref + (size_t)lba * 512, n * 512);
			memcpy(inflight_new, wbuf, n * 512);
			inflight_lba = lba;
			inflight_n = n;
			if (ftl_write(f, lba, n, wbuf)) {
				if (with_cuts && SF.fail_at && (long)SF.nprog >= SF.fail_at) {
					f = power_cut(f, every, &cuts);
					continue;
				}
				if (!SF.fail_at || (long)SF.nprog < SF.fail_at) {
					fprintf(stderr, "write failed at 0x%x+%u (op %ld)\n", lba, n, op);
					return 1;
				}
				return after_failure(f, lba, n, wbuf, op);
			}
			inflight_n = 0;
			memcpy(ref + (size_t)lba * 512, wbuf, n * 512);
			verify(f, lba, n, "right after the write");
		} else if (r < 97) {
			n = 1 + rnd() % MAX_REQ_SECTORS;
			lba = rnd() % total;
			if (lba + n > total)
				n = total - lba;
			verify(f, lba, n, "random read");
		} else if (r < 99) {
			if (ftl_save(f, true)) {
				if (with_cuts && SF.fail_at && (long)SF.nprog >= SF.fail_at) {
					f = power_cut(f, every, &cuts);
					continue;
				}
				if (!SF.fail_at || (long)SF.nprog < SF.fail_at) {
					fprintf(stderr, "saving failed\n");
					return 1;
				}
				return after_failure(f, 0, 1, wbuf, op);
			}
			saves++;
		} else {
			/* clean restart: FtlClose, then everything from the NAND */
			rkftl_close(f, true);
			if (with_cuts && f->wr_failed) {	/* the cut fell in the closing */
				f = power_cut(f, every, &cuts);
				continue;
			}
			check_blocks(f);
			sim_free(f);
			f = sim_load();
			check_blocks(f);
			verify_all(f, "after the restart");
			reloads++;
		}
		if (op % 500 == 0)
			check_blocks(f);
	}
	rkftl_close(f, true);
	sim_free(f);
	f = sim_load();
	check_blocks(f);
	verify_all(f, "final");
	printf("ok: %ld operations, %u saves, %u restarts, %u power cuts, %llu pages programmed, %llu erases, %u free\n",
	       nops, saves, reloads, cuts, (unsigned long long)SF.nprog, (unsigned long long)SF.nerase,
	       f16(f, FI_Q_CNT));
	sim_free(f);
	return 0;
}

#define N(a) ((int)(sizeof(a) / sizeof(a[0])))
static int curve(struct power_supply_battery_ocv_table *t, int uv) { return clamp(power_supply_ocv2cap_simple(t, 54, uv), 0, 100); }
static void poll(int n) { while (n--) { int o = g.capacity; bool settled = g.polls >= GAB_SETTLE_POLLS && !g.restart;
	gab_cap_work(0); assert(g.capacity >= 0 && g.capacity <= 100);
	if (settled) assert(abs(g.capacity - o) <= 1); } }
/* boot; hint = value saved by user space, -1 = none */
static int boot(int uv, bool ac, int hint) { sim_uv = uv; sim_ac = ac; g.polls = g.step_polls = 0; g.capacity = g.hint = -61; poll(3);
	if (hint >= 0) { g.hint = hint; g.restart = true; } poll(20); return g.capacity; }
#define NEAR(v, x, d) do { int _v = (v); if (abs(_v - (x)) > (d)) { printf("line %d: %d instead of %d\n", __LINE__, _v, (x)); return 1; } } while (0)
int main(void)
{
	g.discharge_table = dis; g.discharge_len = N(dis); g.charge_table = chg; g.charge_len = N(chg);
	assert(N(dis) == 54 && N(chg) == 54);
	for (int i = 0; i < 54; i++) {
		assert(curve(dis, dis[i].ocv) == dis[i].capacity && curve(chg, chg[i].ocv) == chg[i].capacity);
		if (i) assert(dis[i].ocv < dis[i-1].ocv && chg[i].ocv < chg[i-1].ocv);
	}
	for (int mv = 3000; mv <= 4300; mv += 5) assert(curve(chg, mv * 1000) <= curve(dis, mv * 1000));
	/* seen on the tablet: 3.87 V, charger connected, real charge about 73%: a first version said 38% */
	printf("boot at 3.87 V with charger: no saved value %d%%, saved 73 -> %d%%\n", boot(3870000, true, -1), boot(3870000, true, 73));
	NEAR(boot(3870000, true, 73), 73, 2);
	NEAR(boot(3870000, true, 100), 74, 3);	/* wrong saved value, e.g. drained while off */
	NEAR(boot(3870000, false, 80), 74, 3); NEAR(boot(3870000, false, 10), 59, 3);
	NEAR(boot(4030000, false, 100), 98, 2); NEAR(boot(3400000, false, 90), 1, 1);
	/* charger connected that does not charge: the value must follow the voltage down */
	boot(4000000, true, 94); for (int i = 0; i < 1440; i++) { sim_uv = 4000000 - 200000L * i / 1440; poll(1); }
	printf("not charging, 4.0 -> 3.8 V in 2 h: 94%% -> %d%%\n", g.capacity); NEAR(g.capacity, 63, 5);
	/* contact that drops every 10 s */
	boot(3950000, true, 60); { int lo = 100, hi = 0; for (int i = 0; i < 400; i++) { sim_ac = (i / 2) % 2; sim_uv = sim_ac ? 3950000 : 3880000; poll(1); lo = min(lo, g.capacity); hi = g.capacity > hi ? g.capacity : hi; }
	printf("bad contact: between %d%% and %d%%\n", lo, hi); assert(hi - lo <= 20); }
	/* 10 h from full to empty, then 4 h of charge, then unplugged */
	boot(4040000, false, -1); for (int i = 0; i < 7200; i++) { sim_uv = 4040000 - 640000L * i / 7200; poll(1); if (i % 1200 == 0) printf("discharge %4.1f h: %d%%\n", i / 720.0, g.capacity); }
	assert(g.capacity <= 2); int low = g.capacity;
	sim_ac = true; for (int i = 0; i < 2880; i++) { int o = g.capacity; sim_uv = 3750000 + 440000L * i / 2880; poll(1); assert(g.capacity >= o); }
	printf("charged for 4 h: %d%% -> %d%%\n", low, g.capacity); assert(g.capacity >= 99);
	sim_ac = false; sim_uv = 4030000; poll(24); printf("unplugged: %d%%\n", g.capacity); assert(g.capacity >= 97);
	puts("PASS"); return 0;
}

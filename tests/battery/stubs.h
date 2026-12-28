#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <assert.h>
struct work_struct { int x; }; struct delayed_work { struct work_struct work; };
struct power_supply_battery_ocv_table { int ocv, capacity; };
struct gab { struct delayed_work cap_work, bat_work; const struct power_supply_battery_ocv_table *discharge_table;
	struct power_supply_battery_ocv_table *charge_table; int discharge_len, charge_len, capacity, voltage_avg, polls, step_polls, hint; bool supplied, restart; void *psy; };
static struct gab g; static int sim_uv; static bool sim_ac;
#define GAB_VOLTAGE 0
#define container_of(p, t, m) (&g)
#define to_delayed_work(w) (w)
#define power_supply_am_i_supplied(p) (sim_ac)
#define power_supply_changed(p) ((void)0)
#define schedule_delayed_work(w, t) ((void)0)
#define usleep_range(a, b) ((void)0)
#define msecs_to_jiffies(x) (x)
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define clamp(v, l, h) ((v) < (l) ? (l) : (v) > (h) ? (h) : (v))
/* lib: include/linux/fixp-arith.h */
static int fixp_linear_interpolate(int x0, int y0, int x1, int y1, int x)
{ if (y0 == y1 || x == x0) return y0; if (x1 == x0 || x == x1) return y1; return y0 + ((y1 - y0) * (x - x0) / (x1 - x0)); }
/* +-10 mV of noise like the real ADC */
static int gab_read_channel(struct gab *b, int c, int *v) { *v = sim_uv + (rand() % 5 - 2) * 5000; return 0; }

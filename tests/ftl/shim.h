/* shim.h: just enough of the kernel API to compile the FTL part in user space */
#ifndef SHIM_H
#define SHIM_H
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef unsigned long long u64;
typedef int8_t s8;
typedef uint16_t __le16;
typedef uint64_t sector_t;
typedef unsigned int gfp_t;

#define __iomem
#define GFP_KERNEL 0
#define EUCLEAN 117
#define EBADMSG 74

#define BIT(n) (1u << (n))
#define BUILD_BUG_ON(c) _Static_assert(!(c), #c)
#define GENMASK(h, l) (((~0u) << (l)) & (~0u >> (31 - (h))))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define DIV_ROUND_UP(n, d) (((n) + (d) - 1) / (d))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define min_t(t, a, b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
#define max_t(t, a, b) ((t)(a) > (t)(b) ? (t)(a) : (t)(b))

#define BITS_PER_LONG (8 * sizeof(long))
#define BITS_TO_LONGS(n) (((n) + BITS_PER_LONG - 1) / BITS_PER_LONG)
#define DECLARE_BITMAP(name, n) unsigned long name[BITS_TO_LONGS(n)]
static inline void set_bit(unsigned int n, unsigned long *a) { a[n / BITS_PER_LONG] |= 1ul << (n % BITS_PER_LONG); }
static inline void clear_bit(unsigned int n, unsigned long *a) { a[n / BITS_PER_LONG] &= ~(1ul << (n % BITS_PER_LONG)); }
static inline int test_bit(unsigned int n, const unsigned long *a) { return !!(a[n / BITS_PER_LONG] & (1ul << (n % BITS_PER_LONG))); }

static inline u16 get_unaligned_le16(const void *p) { const u8 *b = p; return b[0] | b[1] << 8; }
static inline u32 get_unaligned_le32(const void *p) { const u8 *b = p; return b[0] | b[1] << 8 | b[2] << 16 | (u32)b[3] << 24; }
static inline void put_unaligned_le16(u16 v, void *p) { u8 *b = p; b[0] = v; b[1] = v >> 8; }
static inline void put_unaligned_le32(u32 v, void *p) { u8 *b = p; b[0] = v; b[1] = v >> 8; b[2] = v >> 16; b[3] = v >> 24; }
#define le16_to_cpu(x) (x)
#define cpu_to_le16(x) (x)

static inline void *kvmalloc(size_t n, gfp_t g) { (void)g; return malloc(n); }
static inline void *kvcalloc(size_t n, size_t s, gfp_t g) { (void)g; return calloc(n, s); }
static inline void *kvmemdup(const void *p, size_t n, gfp_t g) { void *q = malloc(n); (void)g; if (q) memcpy(q, p, n); return q; }
static inline void kvfree(void *p) { free(p); }
static inline void *kvzalloc(size_t n, gfp_t g) { (void)g; return calloc(1, n); }
static inline void *kvmalloc_array(size_t n, size_t s, gfp_t g) { (void)g; return malloc(n * s); }
#define swap(a, b) do { __typeof__(a) _t = (a); (a) = (b); (b) = _t; } while (0)
#define cond_resched() do { } while (0)
static inline unsigned int jiffies_to_msecs(unsigned long j) { return j; }

struct device { const char *name; };
struct mutex { int x; };
struct clk { int x; };
struct gendisk { int x; };
struct blk_mq_tag_set { int x; };
static inline void mutex_lock(struct mutex *m) { (void)m; }
static inline void mutex_unlock(struct mutex *m) { (void)m; }

extern int sim_verbose;
extern unsigned long jiffies;
#define dev_err(d, ...) do { (void)(d); fprintf(stderr, "ERR: " __VA_ARGS__); } while (0)
#define dev_err_ratelimited dev_err
#define dev_warn_ratelimited dev_warn
#define dev_warn(d, ...) do { (void)(d); if (sim_verbose) fprintf(stderr, "WARN: " __VA_ARGS__); } while (0)
#define dev_info(d, ...) do { (void)(d); if (sim_verbose) fprintf(stderr, "INFO: " __VA_ARGS__); } while (0)
#define dev_dbg(d, ...) do { (void)(d); if (sim_verbose > 1) fprintf(stderr, "DBG: " __VA_ARGS__); } while (0)
#define ndelay(x) do { } while (0)
static inline u32 readl(const volatile void *a) { (void)a; abort(); }
static inline void writel(u32 v, volatile void *a) { (void)v; (void)a; abort(); }

#define module_param(a, b, c)
#define module_param_named(a, b, c, d)
#define MODULE_PARM_DESC(a, b)
typedef char *charp;
#endif

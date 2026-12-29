/*
 * Runs the kernel's own drivers/soc/samsung/exynos-dm.c on the PC with the tables of
 * the 8895 and checks which RAM step comes out for every request.
 * run.sh builds and starts it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <limits.h>
#include <errno.h>
#include <stddef.h>
#include <sys/time.h>
typedef uint32_t u32; typedef int32_t s32; typedef uint64_t u64;
struct list_head { struct list_head *next, *prev; };
#define INIT_LIST_HEAD(h) ((h)->next = (h)->prev = (h))
static void list_add(struct list_head *n, struct list_head *h)
{ n->next = h->next; n->prev = h; h->next->prev = n; h->next = n; }
static void list_del(struct list_head *n) { n->next->prev = n->prev; n->prev->next = n->next; }
#define list_empty(h) ((h)->next == (h))
#define container_of(p, t, m) ((t *)((char *)(p) - offsetof(t, m)))
#define list_for_each_entry(p, h, m) \
	for (p = container_of((h)->next, typeof(*p), m); &p->m != (h); p = container_of(p->m.next, typeof(*p), m))
struct mutex { int l; };
#define mutex_init(m) ((m)->l = 0)
#define mutex_destroy(m)
#define mutex_lock(m) do { if ((m)->l++) { puts("lock taken twice"); exit(1); } } while (0)
#define mutex_unlock(m) ((m)->l--)
struct kobject { int x; };
struct device_node { int x; };
struct device { struct kobject kobj; struct device_node *of_node; };
struct platform_device { struct device dev; };
#define dev_err(d, ...) printf(__VA_ARGS__)
#define dev_info dev_err
#define dev_warn dev_err
#define pr_err printf
#define pr_info printf
#define kzalloc(s, f) calloc(1, s)
#define kfree free
#define do_gettimeofday(t) gettimeofday(t, 0)
#define USEC_PER_SEC 1000000
#define max(a, b) ((a) > (b) ? (a) : (b))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define exynos_ss_dm(a, b, c, d, e) ((void)(d), (void)(e))
#include "exynos-dm.h"
#include "dm_core.h"	/* cut out of exynos-dm.c by run.sh */

static u32 hw[DM_TYPE_END];
static int scaler(enum exynos_dm_type t, u32 f, unsigned int rel) { hw[t] = f; return 0; }
static struct exynos_dm_device D; static struct device dev;
static const u32 little[][2] = {{2002,1352},{1898,1352},{1794,1014},{1690,1014},{1456,845},{1248,845},{1053,676},{949,676},{832,546},{715,421},{598,421},{455,0}};
static const u32 big[][2] = {{2808,2093},{2704,2093},{2652,2093},{2574,2002},{2496,2002},{2314,1794},{2158,1794},{2002,1540},{1937,1540},{1807,1352},{1703,1352},{1469,1014},{1261,1014},{1170,845},{1066,845},{962,676},{858,546},{741,0}};
static const u32 skew[][2] = {{2808,845},{2704,676},{2652,676},{2574,676},{2496,676},{2314,676},{2158,676},{2002,676},{1937,676},{1807,676},{1703,676},{1469,676},{1261,546},{1170,208},{1066,208},{962,208},{858,208},{741,208}};
static const u32 mif[][2] = {{2093,667},{2002,667},{1794,533},{1540,533},{1352,400},{1014,333},{845,267},{676,267},{546,178},{421,178},{286,107},{208,107}};
static void add(enum exynos_dm_type m, enum exynos_dm_type s, bool guide, const u32 (*t)[2], int n)
{
	struct exynos_dm_constraint *c = calloc(1, sizeof(*c)); int i;
	c->freq_table = calloc(n, sizeof(*c->freq_table)); c->table_length = n; c->guidance = guide;
	c->constraint_type = CONSTRAINT_MIN; c->constraint_dm_type = s;
	for (i = 0; i < n; i++) { c->freq_table[i].master_freq = t[i][0] * 1000; c->freq_table[i].constraint_freq = t[i][1] * 1000; }
	register_exynos_dm_constraint_table(m, c);
}
#ifndef MAXSEL
#define MAXSEL rand() % 3
#endif
#define N(a) (int)(sizeof(a) / sizeof(a[0]))
static u32 want[DM_TYPE_END], lo[DM_TYPE_END], hi[DM_TYPE_END];
static void req(enum exynos_dm_type t, u32 f) { unsigned long x = f * 1000UL; want[t] = f; policy_update_call_to_DM(t, t == DM_MIF || t == DM_INT ? x : lo[t] * 1000, hi[t] * 1000); DM_CALL(t, &x); }
static u32 row(const u32 (*t)[2], int n, u32 f) { int i; for (i = n - 1; i >= 0; i--) if (f <= t[i][0]) return t[i][1]; return 0; }
int main(void)
{
	static const u32 mifstep[] = {2093,2002,1794,1540,1352,1014,845,676,546,421,286,208};
	int i, bad = 0, badint = 0, low = 0, n = 0, top = 0; long k;
	D.dev = &dev; exynos_dm = &D;
	for (i = 0; i < DM_TYPE_END; i++) {
		D.dm_data[i].available = i == DM_CPU_CL0 || i == DM_CPU_CL1 || i == DM_MIF || i == DM_INT; D.dm_data[i].dm_type = i;
		INIT_LIST_HEAD(&D.dm_data[i].min_clist); INIT_LIST_HEAD(&D.dm_data[i].max_clist);
		min_order[i] = max_order[i] = DM_EMPTY;
	}
	min_order[DM_TYPE_END] = max_order[DM_TYPE_END] = DM_EMPTY;
	lo[DM_CPU_CL0] = 455; hi[DM_CPU_CL0] = 1690; lo[DM_CPU_CL1] = 741; hi[DM_CPU_CL1] = 2314;
	lo[DM_MIF] = 208; hi[DM_MIF] = 1794; lo[DM_INT] = 107; hi[DM_INT] = 667;
	exynos_dm_data_init(DM_MIF, 208000, 1794000, 1794000); 
#ifndef OLD
	exynos_dm_set_stock_max(DM_MIF, 1794000);
#endif

	add(DM_MIF, DM_INT, true, mif, N(mif));
	exynos_dm_data_init(DM_INT, 107000, 667000, 667000);
	exynos_dm_data_init(DM_CPU_CL0, 455000, 1690000, 1690000); add(DM_CPU_CL0, DM_MIF, false, little, N(little));
	exynos_dm_data_init(DM_CPU_CL1, 741000, 2314000, 2314000); add(DM_CPU_CL1, DM_MIF, false, big, N(big)); add(DM_CPU_CL1, DM_MIF, true, skew, N(skew));
	for (i = 0; i < DM_TYPE_END; i++) if (D.dm_data[i].available) { register_exynos_dm_freq_scaler(i, scaler); hw[i] = D.dm_data[i].cur_freq; }
	req(DM_MIF, 421); req(DM_INT, 178); req(DM_CPU_CL0, 455); req(DM_CPU_CL1, 741);
	srand(1);
	for (k = 0; k < 2000000; k++) {
		u32 need, ex, exint, f; int r = rand() % 100;
		if (r < 30) { f = little[rand() % N(little)][0]; req(DM_CPU_CL0, min(f, hi[DM_CPU_CL0])); }
		else if (r < 60) { f = big[rand() % N(big)][0]; req(DM_CPU_CL1, min(f, hi[DM_CPU_CL1])); }
		else if (r < 90) req(DM_MIF, mifstep[rand() % N(mifstep)]);
		else if (r < 95) req(DM_INT, mif[rand() % N(mif)][1]);
		else if (r < 97) { hi[DM_MIF] = mifstep[MAXSEL]; req(DM_MIF, want[DM_MIF]); }
		else if (r < 98) { hi[DM_CPU_CL1] = big[rand() % 6][0]; req(DM_CPU_CL1, min(want[DM_CPU_CL1], hi[DM_CPU_CL1])); }
		else if (r < 99) { hi[DM_CPU_CL0] = little[rand() % 4][0]; req(DM_CPU_CL0, min(want[DM_CPU_CL0], hi[DM_CPU_CL0])); }
		else { hi[DM_MIF] = 1794; req(DM_MIF, want[DM_MIF]); }	/* restart, or the user goes back */
		need = max(want[DM_MIF], row(little, N(little), min(want[DM_CPU_CL0], hi[DM_CPU_CL0])));
		need = max(need, row(big, N(big), min(want[DM_CPU_CL1], hi[DM_CPU_CL1])));
		need = max(need, row(skew, N(skew), min(want[DM_CPU_CL1], hi[DM_CPU_CL1])));
		ex = need >= 1794 ? hi[DM_MIF] : need;
		exint = max(want[DM_INT], row(mif, N(mif), ex));
		n++; if (hw[DM_MIF] > 1794000) top++;
		if (hw[DM_MIF] > hi[DM_MIF] * 1000) { bad++; if (bad < 20) printf("%ld: RAM %u above the maximum %u\n", k, hw[DM_MIF], hi[DM_MIF]); }
		else if (hw[DM_MIF] != ex * 1000) { bad++; if (bad < 20) printf("%ld: r %d max %u want mif %u little %u/%u big %u/%u -> RAM %u, expected %u\n", k, r, hi[DM_MIF], want[DM_MIF], want[DM_CPU_CL0], hi[DM_CPU_CL0], want[DM_CPU_CL1], hi[DM_CPU_CL1], hw[DM_MIF], ex); }
		if (hw[DM_INT] != exint * 1000) { badint++; if (hw[DM_INT] < exint * 1000) low++; if (badint < 8) printf("%ld: r %d RAM %u INT %u, expected %u\n", k, r, hw[DM_MIF], hw[DM_INT], exint); }
	}
	printf("%d requests, %d of them with the RAM above 1794, %d wrong; INT too low %d, higher than needed %d\n", n, top, bad, low, badint - low);
	return !!bad;
}

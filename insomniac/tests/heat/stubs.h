/* as little of the kernel as the heat limit needs */
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned int u32;
#define ARRAY_SIZE(a) (sizeof(a) / sizeof(a[0]))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define EXYNOS_MAX_TEMP 125
#define unlikely(x) (x)
#define pr_debug(...) do {} while (0)
#define pr_info(...) do {} while (0)
#define pr_warn(...) do {} while (0)
#define pr_err(...) do {} while (0)
#define pr_emerg(...) do {} while (0)
#define CONFIG_CPU_FREQ 1
struct mutex { int held; };
#define DEFINE_MUTEX(m) struct mutex m
#define mutex_lock(m) do { if ((m)->held++) { puts("BAD: deadlock"); exit(1); } } while (0)
#define mutex_unlock(m) ((m)->held--)
struct task_struct { int x; };
struct notifier_block { int x; };
enum { NOTIFY_OK, NOTIFY_BAD };
/* pm_qos: only the maximum of the big cores matters here */
struct pm_qos_request { int class; int value; };
enum { Q_MIN0, Q_MIN1, Q_MAX0, Q_MAX1 };
#define PM_QOS_CLUSTER0_FREQ_MAX_DEFAULT_VALUE 0x7fffffff
#define PM_QOS_CLUSTER1_FREQ_MAX_DEFAULT_VALUE 0x7fffffff
static void pm_qos_update_request(struct pm_qos_request *r, int v);
static int pm_qos_request(int class);
/* cpufreq */
#define CPUFREQ_RELATION_L 0
#define CPUFREQ_RELATION_H 1
#define CPUFREQ_RELATION_C 2
#define CPUFREQ_TABLE_END ~1u
#define CPUFREQ_ENTRY_INVALID ~0u
struct cpufreq_frequency_table { unsigned int driver_data, frequency; };
#define cpufreq_for_each_valid_entry(pos, table) for (pos = table; pos->frequency != CPUFREQ_TABLE_END; pos++)
struct cpufreq_policy { unsigned int cpu, min, max, cur, restore_freq; };
struct list_head { int x; };
struct exynos_cpufreq_domain {
	struct mutex lock; int id, cpus; bool enabled; struct cpufreq_frequency_table *freq_table;
	unsigned int old, dm_type; int pm_qos_min_class, pm_qos_max_class; struct list_head dm_list;
};
static struct cpufreq_policy policies[2];
static struct exynos_cpufreq_domain domains_[2];
struct cpufreq_driver { int (*target)(struct cpufreq_policy *, unsigned int, unsigned int); int (*target_index)(struct cpufreq_policy *, unsigned int); };
static struct cpufreq_driver *cpufreq_driver;
static struct cpufreq_frequency_table *cpufreq_frequency_get_table(unsigned int cpu) { return 0; }
static int __target_index(struct cpufreq_policy *p, struct cpufreq_frequency_table *t, int i) { return -1; }
#define cpufreq_disabled() 0
#define static_governor(p) 0
#define find_domain(cpu) (&domains_[(cpu) >= 4])
#define find_domain_pm_qos_class(c) (&domains_[(c) & 1])
#define cpumask_first(c) (*(c))
#define cpufreq_cpu_get(cpu) (&policies[(cpu) >= 4])
#define cpufreq_cpu_put(p) do {} while (0)
#define get_freq(d) ((d)->old)
#define index_to_freq(t, i) ((t)[i].frequency)
#define BUG_ON(x) abort()
#define list_empty(l) 0
static int scale(struct exynos_cpufreq_domain *d, struct cpufreq_policy *p, unsigned int f) { p->cur = f; return 0; }
static void update_dm_constraint(struct exynos_cpufreq_domain *d, struct cpufreq_policy *n) { }
static int DM_CALL(int type, unsigned long *f);
/* the thread */
struct exynos_tmu_data { int (*tmu_read)(struct exynos_tmu_data *); };
static struct exynos_tmu_data *cpu_tmu_data;
static unsigned long jiffies;	/* 1 ms each */
#define jiffies_to_msecs(j) (j)
#define msecs_to_jiffies(j) (j)
static int kthread_should_stop(void);
static void schedule_timeout_interruptible(int ms);
static void sys_sync(void) { }
static void emergency_sync(void) { }
static void emergency_restart(void) { }
static void kernel_power_off(void);
static unsigned int cpu4_min_freq = 741000, cpu0_min_freq = 455000, cpu4_max_freq = 2314000, cpu0_max_freq = 1690000;
static unsigned int cpu4_dvfs_limit_freq_vol, cpu0_dvfs_limit_freq_vol;
static bool dvfs_vol_limited;

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
typedef unsigned int u32;
#define ARRAY_SIZE(a) (sizeof(a) / sizeof(a[0]))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define MIN min
#define MAX max
#define min_t(t, a, b) min((t)(a), (t)(b))
#define EXYNOS_MAX_TEMP 125
#define CONFIG_MALI_DVFS 1
#define unlikely(x) (x)
#define pr_info(...) do {} while (0)
#define pr_warn(...) do {} while (0)
#define pr_err(...) do {} while (0)
#define pr_emerg(...) do {} while (0)
#define GPU_LOG(...) do {} while (0)
#define DVFS_ASSERT(x) do {} while (0)
#define gpu_control_is_power_on(k) 1
#define spin_lock_irqsave(l, f) do { if ((*(l))++) { puts("BAD: deadlock"); exit(1); } } while (0)
#define spin_unlock_irqrestore(l, f) ((*(l))--)
struct mutex { int held; };
#define DEFINE_MUTEX(m) struct mutex m
#define mutex_lock(m) do { if ((m)->held++) { puts("BAD: deadlock"); exit(1); } } while (0)
#define mutex_unlock(m) ((m)->held--)
struct exynos_tmu_data { int (*tmu_read)(struct exynos_tmu_data *); };
static struct exynos_tmu_data *gpu_tmu_data;
static unsigned long jiffies;	/* 1 ms each */
#define jiffies_to_msecs(j) (j)
#define msecs_to_jiffies(j) (j)
static int kthread_should_stop(void);
static void schedule_timeout_interruptible(int ms);
static void sys_sync(void) { }
static void emergency_sync(void) { }
static void emergency_restart(void) { }
static void kernel_power_off(void);
static unsigned int gpu_min_freq, gpu_dvfs_limit_freq_vol, dvfs_sleep_time_ms = 6;
static bool is_suspend, dvfs_vol_limited;

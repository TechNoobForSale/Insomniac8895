/* the phone */
static struct cpufreq_frequency_table t4[] = { {0, 2808000}, {1, 2704000}, {2, 2652000}, {3, 2574000}, {4, 2496000},
	{5, 2314000}, {6, 2158000}, {7, 2002000}, {8, 1937000}, {9, 1807000}, {10, 1703000}, {11, 1469000}, {12, 1261000},
	{13, 1170000}, {14, 1066000}, {15, 962000}, {16, 858000}, {17, 741000}, {18, CPUFREQ_TABLE_END} };
static struct cpufreq_frequency_table t0[] = { {0, 2002000}, {1, 1898000}, {2, 1794000}, {3, 1690000}, {4, 1456000},
	{5, 1248000}, {6, 1053000}, {7, 949000}, {8, 832000}, {9, 715000}, {10, 598000}, {11, 455000}, {12, CPUFREQ_TABLE_END} };
static struct pm_qos_request *reqs[8];
static int nreqs;

static int pm_qos_request(int class)
{
	int i, v = class >= Q_MAX0 ? 0x7fffffff : 0;
	for (i = 0; i < nreqs; i++)
		if (reqs[i]->class == class)
			v = class >= Q_MAX0 ? min(v, reqs[i]->value) : max(v, reqs[i]->value);
	return v;
}
static void pm_qos_update_request(struct pm_qos_request *r, int v)
{
	int class = r->class, old = pm_qos_request(class), new;
	r->value = v;
	new = pm_qos_request(class);
	if (new != old)
		exynos_cpufreq_pm_qos_callback(0, new, &class);
}
/* what exynos-dm.c does with a request of the CPU: the maximum wins, then the driver is called back */
static int DM_CALL(int type, unsigned long *f)
{
	struct cpufreq_policy *p = &policies[type];
	unsigned int lo = max(p->min, pm_qos_request(Q_MIN0 + type)), hi = min(p->max, pm_qos_request(Q_MAX0 + type));
	unsigned int t = max(*f, lo), rel = CPUFREQ_RELATION_L;
	if (t >= hi) { t = hi; rel = CPUFREQ_RELATION_H; }
	return __exynos_cpufreq_target(p, t, rel);
}

static struct { const char *name; int limit, min_is_max, load_ms, idle_ms, rewrite_ms, start; double ambient; } s, tests[] = {
	{ "full load, lowest clock = highest clock", 100, 1, 1, 0, 0, 0, 70 },
	{ "full load", 100, 0, 1, 0, 0, 0, 70 },
	{ "full load, limit 70", 70, 0, 1, 0, 0, 0, 45 },
	{ "full load, limit 70, lowest = highest clock", 70, 1, 1, 0, 0, 0, 45 },
	{ "bursts of 0.5 s, lowest = highest clock", 100, 1, 500, 500, 0, 0, 70 },
	{ "an app writes the highest clock every 2 s", 100, 0, 1, 0, 2000, 0, 70 },
	{ "an app writes it every 2 s, lowest = highest", 100, 1, 1, 0, 2000, 0, 70 },
	{ "overclock 2808, lowest = highest clock", 100, 1, 1, 0, 0, 2808000, 60 },
	{ "cool phone, must not slow down", 100, 1, 1, 0, 0, 0, 30 },
};
#define LEN 30000
static double fast, slow, sum, over_ms;
static long n;
static int peak, off, changes, vol_at;
static unsigned int last_f;

static int tmu(struct exynos_tmu_data *d) { return (int)(s.ambient + slow + fast); }
static void kernel_power_off(void) { off = 1; }
static int kthread_should_stop(void) { return off || jiffies >= LEN; }
static double power(double ghz) { double v = ghz < 0.8 ? 0.6 : 0.6 + (ghz - 0.8) * 0.23; return ghz * v * v; }

static void schedule_timeout_interruptible(int ms)
{
	while (ms--) {
		bool busy = !s.idle_ms || jiffies % (s.load_ms + s.idle_ms) < s.load_ms;
		double big = policies[1].cur / 1e6, lit = policies[0].cur / 1e6;
		double w = busy ? power(big) + 0.12 * power(lit) : 0.05;

		jiffies++;
		fast += (w * 21 - fast) / 40;		/* the cores themselves: 40 ms */
		slow += (w * 8 - slow) / 9000;		/* the phone: seconds */
		if (tmu(0) > peak) peak = tmu(0);
		if (jiffies > 1000) {	/* the first second may hit the limit from full speed */
			sum += big; n++;
			if (tmu(0) > s.limit + 2) over_ms++;
		}
		if (policies[1].cur != last_f) { changes++; last_f = policies[1].cur; }
		/* the governor asks for the highest clock all the time */
		if (jiffies % 20 == 0) {
			__cpufreq_driver_target(&policies[1], policies[1].max, CPUFREQ_RELATION_H);
			__cpufreq_driver_target(&policies[0], policies[0].max, CPUFREQ_RELATION_H);
		}
		if (s.rewrite_ms && jiffies % s.rewrite_ms == 0) { sanitize_cpu_dvfs(false); vol_at = jiffies + 1500; }
		if (vol_at && jiffies == vol_at) {	/* sanitize_cpu_gpu_dvfs_vol_thread() */
			pm_qos_update_request(&cpu_maxlock_cl1, cpu4_max_freq);
			pm_qos_update_request(&cpu_maxlock_cl0, cpu0_max_freq);
			cpu4_dvfs_limit_freq_vol = cpu4_max_freq; cpu0_dvfs_limit_freq_vol = cpu0_max_freq;
		}
	}
}

int main(void)
{
	static struct exynos_tmu_data td = { tmu };
	static struct cpufreq_driver drv = { exynos_cpufreq_target };
	int i, bad = 0;

	cpu_tmu_data = &td; cpufreq_driver = &drv;
	reqs[nreqs++] = &cpu_maxlock_cl0; reqs[nreqs++] = &cpu_maxlock_cl1;
	cpu_maxlock_cl0.class = Q_MAX0; cpu_maxlock_cl1.class = Q_MAX1;
#ifdef NEW
	reqs[nreqs++] = &cpu_heatlock_cl0; reqs[nreqs++] = &cpu_heatlock_cl1;
	cpu_heatlock_cl0.class = Q_MAX0; cpu_heatlock_cl1.class = Q_MAX1;
#endif
	printf("%-46s %5s %6s %9s %9s %8s\n", "", "limit", "peak", "too hot", "big, GHz", "changes");
	for (i = 0; i < ARRAY_SIZE(tests); i++) {
		unsigned int top;
		bool fail;

		s = tests[i]; top = s.start ? s.start : 2314000;
		jiffies = 0; fast = slow = sum = over_ms = 0; n = peak = off = changes = vol_at = 0;
		cpu4_max_freq = top; cpu4_min_freq = s.min_is_max ? top : 741000; cpu0_min_freq = s.min_is_max ? 1690000 : 455000;
		policies[1] = (struct cpufreq_policy){ 4, cpu4_min_freq, top, top }; policies[0] = (struct cpufreq_policy){ 0, cpu0_min_freq, 1690000, 1690000 };
		domains_[1] = (struct exynos_cpufreq_domain){ .id = 1, .cpus = 4, .enabled = 1, .freq_table = t4, .old = top, .dm_type = 1, .pm_qos_min_class = Q_MIN1, .pm_qos_max_class = Q_MAX1 };
		domains_[0] = (struct exynos_cpufreq_domain){ .id = 0, .cpus = 0, .enabled = 1, .freq_table = t0, .old = 1690000, .dm_type = 0, .pm_qos_min_class = Q_MIN0, .pm_qos_max_class = Q_MAX0 };
		cpu4_dvfs_limit_freq_vol = top; cpu0_dvfs_limit_freq_vol = 1690000;
		cpu4_dvfs_limit_freq = cpu0_dvfs_limit_freq = 0;
		cpu_maxlock_cl0.value = cpu_maxlock_cl1.value = 0x7fffffff;
#ifdef NEW
		cpu_heatlock_cl0.value = cpu_heatlock_cl1.value = 0x7fffffff;
#endif
		cpu_dvfs_max_temp_user = s.limit;
		cpu_dvfs_kthread(0);
		fail = off || over_ms > 300 || (s.ambient == 30 && changes > 1);
		bad += fail;
		printf("%-46s %5d %6d %7.0fms %9.2f %8d %s%s\n", s.name, s.limit, peak, over_ms, n ? sum / n : 0, changes, off ? "SHUTDOWN " : "", fail ? "BAD" : "ok");
	}
	return bad != 0;
}

static const struct { const char *name; int limit, lo, hi, rewrite_ms, vol; double ambient; } tests[] = {
	{ "full load 839, lowest = highest clock", 100, 839000, 839000, 0, 0, 80 },
	{ "full load 839", 100, 260000, 839000, 0, 0, 80 },
	{ "full load 572, lowest = highest, limit 70", 70, 572000, 572000, 0, 0, 55 },
	{ "full load 572, limit 70", 70, 260000, 572000, 0, 0, 55 },
	{ "an app writes the highest clock every 2 s", 100, 839000, 839000, 2000, 0, 80 },
	{ "weak battery (limit 385), lowest = highest", 100, 572000, 572000, 0, 385000, 30 },
	{ "cool phone, must not slow down", 100, 572000, 572000, 0, 0, 30 },
}, *s;
#define LEN 30000
static double fast, slow, sum, over_ms;
static long n;
static int peak, off, changes, last_f, wrong;

int gpu_set_target_clk_vol(int clk, bool pending)
{
	int t = gpu_check_target_clock(platform, clk);
	if (t < 0) { wrong++; return -1; }
	platform->cur_clock = t;
	return 0;
}
static int tmu(struct exynos_tmu_data *d) { return (int)(s->ambient + slow + fast); }
static void kernel_power_off(void) { off = 1; }
static int kthread_should_stop(void) { return off || jiffies >= LEN; }
static void schedule_timeout_interruptible(int ms)
{
	while (ms--) {
		double ghz = platform->cur_clock / 1e6, v = 0.6 + ghz * 0.3, w = ghz * v * v * 4;

		jiffies++;
		fast += (w * 9 - fast) / 60;
		slow += (w * 5 - slow) / 9000;
		if (tmu(0) > peak) peak = tmu(0);
		if (jiffies > 1000) {
			sum += ghz; n++;
			if (tmu(0) > s->limit + 2) over_ms++;
		}
		if (platform->cur_clock != last_f) { changes++; last_f = platform->cur_clock; }
		if (jiffies % 20 == 0)	/* the governor at full load */
			gpu_set_target_clk_vol(platform->gpu_max_clock, false);
		if (s->rewrite_ms && jiffies % s->rewrite_ms == 0) sanitize_gpu_dvfs(false);
		if (s->vol && jiffies == 5000) {
			dvfs_vol_limited = true; gpu_dvfs_limit_freq_vol = s->vol;
			gpu_dvfs_clock_lock(GPU_DVFS_MAX_LOCK, DVFS_LOCK, s->vol);
		}
		if (s->vol && jiffies == 20000 && platform->cur_clock != s->vol) { wrong++; }
		if (s->vol && jiffies == 20000) {
			dvfs_vol_limited = false; gpu_dvfs_limit_freq_vol = platform->gpu_max_clock;
			gpu_dvfs_clock_lock(GPU_DVFS_MAX_LOCK, DVFS_LOCK, platform->gpu_max_clock);
		}
	}
}

int main(void)
{
	static const int clocks[] = { 839000, 764000, 683000, 572000, 546000, 455000, 385000, 338000, 260000 };
	static struct exynos_tmu_data td = { tmu };
	int i, k, bad = 0;

	gpu_tmu_data = &td;
	printf("%-46s %5s %6s %9s %9s %8s\n", "", "limit", "peak", "too hot", "GPU, GHz", "changes");
	for (i = 0; i < ARRAY_SIZE(tests); i++) {
		bool fail;

		s = &tests[i];
		ctx = (struct exynos_context){ .dvfs_status = 1, .gpu_min_clock = s->lo, .gpu_max_clock = s->hi, .gpu_max_clock_limit = 839000, .cur_clock = s->hi, .power_status = 1, .table_size = ARRAY_SIZE(clocks) };
		for (k = 0; k < ARRAY_SIZE(clocks); k++) ctx.table[k].clock = clocks[k];
		jiffies = 0; fast = slow = sum = over_ms = 0; n = peak = off = changes = wrong = 0; last_f = s->hi;
		gpu_min_freq = s->lo; gpu_dvfs_limit_freq_vol = s->hi; dvfs_vol_limited = false; gpu_dvfs_limit_freq = 0;
		gpu_dvfs_max_temp_user = s->limit;
		gpu_dvfs_kthread(0);
		fail = off || wrong || over_ms > 300 || (s->ambient == 30 && !s->vol && changes) ||
		       (s->vol && (platform->cur_clock != s->hi || platform->gpu_min_clock != s->lo));
		bad += fail;
		printf("%-46s %5d %6d %7.0fms %9.3f %8d %s%s\n", s->name, s->limit, peak, over_ms, n ? sum / n : 0, changes, off ? "SHUTDOWN " : "", fail ? "BAD" : "ok");
	}
	return bad != 0;
}

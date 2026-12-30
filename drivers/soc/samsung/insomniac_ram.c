/*
 * Insomniac: RAM steps above Samsung's 1794 MHz and a faster crossbar for the
 * Exynos 8895. What is written and why: insomniac_ram.h.
 *
 * /sys/kernel/insomniac/crossbar	"<MHz>" or "<MHz> <mV>". 933 = stock, 936 to 1040
 *	in steps of 13. It counts while the RAM is at 1794 or above, the slower RAM steps
 *	keep their own crossbar clocks. The phone always starts with 933.
 *
 * /sys/kernel/insomniac/boot	the overclock that comes by itself, 120 s after the start:
 *	"1" on (default), "0" off, "<RAM MHz> <crossbar MHz> [<crossbar mV>]" other
 *	clocks. Written later, it counts at once, and "0" goes back to stock. After a
 *	crash nothing is applied until the next ordinary restart. Reading shows the state.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include <linux/delay.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/kobject.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/pm_qos.h>
#include <linux/sysfs.h>
#include <linux/workqueue.h>
#include <dt-bindings/clock/exynos8895.h>
#include <soc/samsung/cal-if.h>
#include <soc/samsung/exynos-dm.h>
#include <soc/samsung/insomniac_ram.h>

#define SRAM_BASE	0x16500000
#define SRAM_SIZE	0xb400
#define RAM_NOW		0x8f48		/* kHz of the step the RAM is at */

static void __iomem *sram;
static u32 rd(u32 offset) { return readl(sram + offset); }
static void wr(u32 offset, u32 value) { writel(value, sram + offset); }
#include "insomniac_ram.h"

/*
 * The crossbar hangs on the supply of INT. At 933 MHz the 533 step's voltage is
 * enough, above that the RAM's steps from 1794 on ask for INT 667 and that step
 * gets the crossbar's voltage. While this changes, the RAM is held below 1794 and
 * INT below 667, so that the next switch to these steps sets clock and voltage.
 */
#define INT_SUPPLY	1		/* fvmap's number of INT */
#define INT_FAST	667000
#define INT_STOCK	533000
#define RAM_STOCK_MAX	1794000
#define RAM_BELOW	1540000
#define BAR_MV		850		/* 1040 passed with it */
#define BAR_MV_MAX	950		/* limit of the supply in the device tree */

static DEFINE_MUTEX(bar_lock);
static struct pm_qos_request ram_hold, int_hold;
static int bar_mhz = BAR_STOCK, bar_mv;
static u32 int_uv;			/* INT 667's own voltage, once known */

extern void update_fvmap(int id, int rate, int volt);
extern u32 fvmap_get_voltage(int id, u32 rate);

/* update_fvmap() asks here for every new voltage of INT 667, whoever sets it */
u32 insomniac_int_voltage(u32 uv)
{
	int_uv = uv;
	return max_t(u32, uv, bar_mv * 1000);
}

static bool held(void)
{
	return rd(RAM_NOW) <= RAM_BELOW && cal_dfs_get_rate(ACPM_DVFS_INT) <= INT_STOCK;
}

static int bar_set(int mhz, int mv)
{
	bool fast = mhz != BAR_STOCK;
	int i, ret = 0;

	if (!bar_valid(mhz) || mv < 0 || mv > BAR_MV_MAX)
		return -EINVAL;
	if (!fast)
		mv = 0;

	mutex_lock(&bar_lock);
	if (mhz == bar_mhz && mv == bar_mv)
		goto out;

	pm_qos_update_request(&ram_hold, RAM_BELOW);
	pm_qos_update_request(&int_hold, INT_STOCK);
	for (i = 0; i < 100 && !held(); i++)
		msleep(10);
	if (!held()) {
		pr_err("insomniac: RAM %u, INT %lu are in use, crossbar not changed\n",
		       rd(RAM_NOW), cal_dfs_get_rate(ACPM_DVFS_INT));
		ret = -EBUSY;
		goto release;
	}

	if (!int_uv)
		int_uv = fvmap_get_voltage(INT_SUPPLY, INT_FAST);
	bar_mv = mv;
	update_fvmap(INT_SUPPLY, INT_FAST, int_uv);
	exynos_dm_change_constraint(DM_MIF, DM_INT, RAM_STOCK_MAX, fast ? INT_FAST : INT_STOCK);
	bar_write(mhz);
	bar_mhz = mhz;
	pr_info("insomniac: crossbar %d MHz, INT 667 at %u uV\n", mhz,
		fvmap_get_voltage(INT_SUPPLY, INT_FAST));
release:
	pm_qos_update_request(&int_hold, PM_QOS_DEVICE_THROUGHPUT_MAX_DEFAULT_VALUE);
	pm_qos_update_request(&ram_hold, PM_QOS_BUS_THROUGHPUT_MAX_DEFAULT_VALUE);
out:
	mutex_unlock(&bar_lock);
	return ret;
}

static ssize_t crossbar_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	return sprintf(buf, "%d\n", bar_mhz);
}

static ssize_t crossbar_store(struct kobject *kobj, struct kobj_attribute *attr,
			      const char *buf, size_t count)
{
	int mhz, mv = BAR_MV, ret;

	if (sscanf(buf, "%d %d", &mhz, &mv) < 1)
		return -EINVAL;
	ret = bar_set(mhz, mv);
	return ret ? ret : count;
}
static struct kobj_attribute crossbar = __ATTR(crossbar, 0644, crossbar_show, crossbar_store);

/*
 * The overclock after the boot. ThunderTweaks and hKtweaks write their settings 10
 * seconds after Android is up, this comes after them.
 */
static int boot_wait = 120;
module_param(boot_wait, int, 0444);

static DEFINE_MUTEX(boot_lock);
static bool boot_on = true, boot_passed;
static int boot_ram = INSOMNIAC_RAM_TOP / 1000, boot_bar = BAR_MAX, boot_mv = BAR_MV;
static int boot_tries, boot_ret, reset_reason;
static enum { BOOT_WAITS, BOOT_DONE, BOOT_FAILED, BOOT_CRASHED, BOOT_OFF } boot_state;
static const char * const boot_text[] = {
	"waiting", "applied", "failed", "skipped, the last run crashed", "off",
};

static int __init reset_reason_setup(char *arg)
{
	get_option(&arg, &reset_reason);
	return 0;
}
early_param("sec_debug.reset_reason", reset_reason_setup);

/* the bootloader's number: 1 to 6 and 10 are crashes, watchdogs, held keys and heat */
static bool last_run_crashed(void)
{
	return (reset_reason >= 1 && reset_reason <= 6) || reset_reason == 10;
}

static void boot_fn(struct work_struct *work);
static DECLARE_DELAYED_WORK(boot_work, boot_fn);

static void boot_apply(void)
{
	boot_ret = bar_set(boot_bar, boot_mv);
	if (!boot_ret)
		boot_ret = min(exynos_devfreq_ram_max(boot_ram * 1000), 0);
	if (boot_ret == -EBUSY && ++boot_tries < 10) {
		boot_state = BOOT_WAITS;
		queue_delayed_work(system_freezable_wq, &boot_work, 10 * HZ);
		return;
	}
	boot_state = boot_ret ? BOOT_FAILED : BOOT_DONE;
	pr_info("insomniac: RAM up to %d MHz, crossbar %d MHz: %d\n", boot_ram, boot_bar, boot_ret);
}

static void boot_fn(struct work_struct *work)
{
	mutex_lock(&boot_lock);
	boot_passed = true;
	if (boot_state == BOOT_WAITS)
		boot_apply();
	mutex_unlock(&boot_lock);
}

/* only what still is as it was set here, a later choice of the user stays */
static void boot_undo(void)
{
	if (exynos_devfreq_ram_max(0) == boot_ram * 1000)
		exynos_devfreq_ram_max(RAM_STOCK_MAX);
	if (bar_mhz == boot_bar)
		bar_set(BAR_STOCK, 0);
}

static ssize_t boot_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	int len;

	mutex_lock(&boot_lock);
	len = sprintf(buf, "%d RAM %d MHz, crossbar %d MHz at %d mV, %d s after the start: %s (last restart %d)\n",
		      boot_on, boot_ram, boot_bar, boot_mv, boot_wait, boot_text[boot_state],
		      reset_reason);
	mutex_unlock(&boot_lock);
	return len;
}

static ssize_t boot_store(struct kobject *kobj, struct kobj_attribute *attr,
			  const char *buf, size_t count)
{
	int ram, bar, mv = BAR_MV, n = sscanf(buf, "%d %d %d", &ram, &bar, &mv);

	if (n < 1 || (n == 1 && ram != 0 && ram != 1))
		return -EINVAL;
	if (n > 1 && ((ram != 1794 && ram != 2002 && ram != INSOMNIAC_RAM_TOP / 1000) ||
		      !bar_valid(bar) || mv < 0 || mv > BAR_MV_MAX))
		return -EINVAL;

	mutex_lock(&boot_lock);
	boot_on = n > 1 || ram;
	if (!boot_on && boot_state == BOOT_DONE)
		boot_undo();
	if (n > 1) {
		boot_ram = ram;
		boot_bar = bar;
		boot_mv = mv;
	}
	if (!boot_on) {
		boot_state = BOOT_OFF;
	} else if (boot_passed) {
		cancel_delayed_work(&boot_work);
		boot_tries = 0;
		boot_apply();
	} else {
		boot_state = last_run_crashed() ? BOOT_CRASHED : BOOT_WAITS;
	}
	mutex_unlock(&boot_lock);
	return count;
}
static struct kobj_attribute boot_file = __ATTR(boot, 0644, boot_show, boot_store);

/*
 * The RAM's driver calls this before it tells the power chip its steps. Returns the
 * highest one that can be used in kHz. 0: these are not the tables this was made for,
 * nothing was changed, 1794 stays the maximum.
 */
u32 insomniac_ram_init(void)
{
	struct kobject *dir;
	int bad;

	sram = ioremap(SRAM_BASE, SRAM_SIZE);
	if (!sram)
		return 0;
	bad = ram_check();
	if (bad) {
		pr_err("insomniac: unknown RAM table (%d), only Samsung's steps\n", bad);
		iounmap(sram);
		sram = NULL;
		return 0;
	}
	ram_write_steps();
	pr_info("insomniac: RAM up to %d MHz\n", INSOMNIAC_RAM_TOP / 1000);

	pm_qos_add_request(&ram_hold, PM_QOS_BUS_THROUGHPUT_MAX, PM_QOS_BUS_THROUGHPUT_MAX_DEFAULT_VALUE);
	pm_qos_add_request(&int_hold, PM_QOS_DEVICE_THROUGHPUT_MAX, PM_QOS_DEVICE_THROUGHPUT_MAX_DEFAULT_VALUE);
	dir = kobject_create_and_add("insomniac", kernel_kobj);
	if (!dir || sysfs_create_file(dir, &crossbar.attr) || sysfs_create_file(dir, &boot_file.attr))
		pr_err("insomniac: no files in /sys/kernel/insomniac\n");
	if (last_run_crashed())
		boot_state = BOOT_CRASHED;
	queue_delayed_work(system_freezable_wq, &boot_work, boot_wait * HZ);
	return INSOMNIAC_RAM_TOP;
}

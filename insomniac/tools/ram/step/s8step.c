/*
 * Exynos 8895, for the Insomniac kernel, a test tool: turns the unused RAM step
 * 2002 into a copy of the trained 1794 step with a clock of its own (core.h).
 *
 *   echo "<clock> <timings> <crossbar> <correction>" > /sys/module/s8step/parameters/slot
 *   cat /sys/module/s8step/parameters/now	the power chip's current step, and RAM and
 *						crossbar clock from the clock registers
 *
 * Write "slot" only while the RAM's maximum is 1794. It counts from the next switch to
 * 2002 on. rmmod and every restart bring the stock tables back.
 */
#include <linux/module.h>
#include <linux/io.h>

static u8 __iomem *sram;
static void __iomem *cmu, *mif;
static u32 rd(u32 o) { return readl(sram + o); }
static void wr(u32 o, u32 v) { writel(v, sram + o); }
#include "core.h"

static DEFINE_MUTEX(lock);
static bool ready;

static int slot_get(char *buf, const struct kernel_param *kp)
{
	u32 w = rd(WRITE_CORR(0, SLOT));

	return sprintf(buf, "clock %u timing %08x phy %08x mode %x crossbar source %x correction %d,%d\n",
		       (rd(PLL(SLOT)) >> 16) * 13 / 3, rd(TIMING(SLOT) + 4), rd(PHY(SLOT)), rd(MODE(SLOT) + 4),
		       rd(SOURCE(SLOT)) >> 8 & 0xffff, (s8)(w >> 16), (s8)(w >> 24));
}
static int slot_set(const char *val, const struct kernel_param *kp)
{
	int c, t, b, k, r;

	if (!ready || sscanf(val, "%d %d %d %d", &c, &t, &b, &k) != 4)
		return -EINVAL;
	mutex_lock(&lock);
	r = core_set(c, t, b, k);
	mutex_unlock(&lock);
	return r ? -EINVAL : 0;
}
static const struct kernel_param_ops slot_ops = { .get = slot_get, .set = slot_set };
module_param_cb(slot, &slot_ops, NULL, 0600);

/* 26 MHz * M / P / 2^S */
static unsigned int khz(void __iomem *reg)
{
	u32 v = readl(reg);
	unsigned int m = v >> 16 & 0x3ff, p = v >> 8 & 0x3f, s = v & 7;

	return p ? 26000 * m / p >> s : 0;
}
static int now_get(char *buf, const struct kernel_param *kp)
{
	unsigned int mux = readl(cmu + 0x1034) & 7, div = (readl(cmu + 0x1834) & 0xf) + 1;

	return sprintf(buf, "step %u RAM %u crossbar %u\n", rd(CURRENT) / 1000, khz(mif + 0x100) / 2000,
		       mux < 2 ? khz(cmu + (mux ? 0x140 : 0x120)) / 2000 / div : 0);
}
static const struct kernel_param_ops now_ops = { .get = now_get };
module_param_cb(now, &now_ops, NULL, 0400);

static void s8step_exit(void)
{
	if (ready)
		core_restore();
#ifndef TEST
	if (sram)
		iounmap(sram);
	if (cmu)
		iounmap(cmu);
	if (mif)
		iounmap(mif);
#endif
}
#ifdef TEST	/* the emulator has no power chip: a copy of its memory from a file */
#include <linux/fs.h>
static u8 copy[0xb400] __aligned(8), regs[0x2000] __aligned(8);
static void s8step_map(void)
{
	struct file *f = filp_open("/acpm.bin", O_RDONLY, 0);

	pr_info("T: %d bytes\n", IS_ERR(f) ? -1 : kernel_read(f, 0, copy, sizeof(copy)));
	*(u32 *)(regs + 0x100) = 0xa19e0310;
	*(u32 *)(regs + 0x140) = 0xa11f0410;
	*(u32 *)(regs + 0x1034) = 1;
	sram = (void __iomem *)copy;
	cmu = mif = (void __iomem *)regs;
}
#else
static void s8step_map(void)
{
	sram = ioremap(0x16500000, 0xb400);
	cmu = ioremap(0x15a80000, 0x2000);
	mif = ioremap(0x16000000, 0x1000);
}
#endif
static int __init s8step_init(void)
{
	int bad = -1;

	s8step_map();
	if (sram && cmu && mif)
		bad = core_check();
	if (bad) {
		pr_err("s8step: not the table this was made for (%d), nothing was changed\n", bad);
		s8step_exit();
		return -ENODEV;
	}
	core_save();
	ready = true;
	return 0;
}
module_init(s8step_init);
module_exit(s8step_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Exynos 8895: RAM step with a clock of its own");

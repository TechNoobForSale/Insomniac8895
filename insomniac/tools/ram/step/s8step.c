/*
 * Exynos 8895, for the Insomniac kernel, a test tool: turns the unused RAM step
 * 2002 into a copy of the trained 1794 step with a clock of its own (core.h).
 *
 *   echo "<clock> <timings> <crossbar> <correction> [<training> [<gate>]]" > /sys/module/s8step/parameters/slot
 *   cat /sys/module/s8step/parameters/now	the power chip's current step, and RAM and
 *						crossbar clock from the clock registers
 *   cat /proc/s8look	the registers of the RAM's PHY and controller, all four channels. Only
 *			those that are not 0. "echo 1 > .../whole" first: also the ones that
 *			the power chip never touches
 *
 * Write "slot" only while the RAM's maximum is 1794. It counts from the next switch to
 * 2002 on. rmmod and every restart bring the stock tables back.
 */
#include <linux/module.h>
#include <linux/io.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>

static u8 __iomem *sram;
static void __iomem *cmu, *mif, *phy[4], *smc[4];
static u32 rd(u32 o) { return readl(sram + o); }
static void wr(u32 o, u32 v) { writel(v, sram + o); }
#include "core.h"

static DEFINE_MUTEX(lock);
static bool ready;

static int slot_get(char *buf, const struct kernel_param *kp)
{
	u32 w = rd(WRITE_CORR(0, SLOT));

	return sprintf(buf, "clock %u timing %08x training %x,%x phy %08x,%08x mode %x crossbar source %x correction %d,%d\n",
		       (rd(PLL(SLOT)) >> 16) * 13 / 3, rd(TIMING(SLOT) + 4),
		       rd(TRAIN_SWITCH(SLOT)), rd(TRAIN_TIMER(SLOT)), rd(PHY(SLOT)), rd(PHY(SLOT) + 8), rd(MODE(SLOT) + 4),
		       rd(SOURCE(SLOT)) >> 8 & 0xffff, (s8)(w >> 16), (s8)(w >> 24));
}
static int slot_set(const char *val, const struct kernel_param *kp)
{
	int c, t, b, k, n = 2, g = 0, r;

	if (!ready || sscanf(val, "%d %d %d %d %d %d", &c, &t, &b, &k, &n, &g) < 4)
		return -EINVAL;
	mutex_lock(&lock);
	r = core_set(c, t, b, k, n, g);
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

/* PHY: what the power chip itself reads or writes, then up to the end of its registers */
static bool whole;
module_param(whole, bool, 0600);
static const u16 known[][2] = { { 0x000, 0x01c }, { 0x040, 0x040 }, { 0x0b0, 0x0e0 }, { 0x3c8, 0x3ec }, { 0x400, 0x400 },
				{ 0x7c0, 0x810 }, { 0x880, 0x8d0 }, { 0x934, 0x938 }, { 0xa00, 0xa04 } };
static const u16 all[][2] = { { 0x000, 0xa3c } };
static const u16 control[][2] = { { 0x058, 0x0ec }, { 0x1d0, 0x240 }, { 0x364, 0x368 } };

static void block(struct seq_file *s, const char *name, void __iomem *base, const u16 (*r)[2], int n)
{
	int i, o, c = 0;

	for (i = 0; i < n; i++)
		for (o = r[i][0]; o <= r[i][1]; o += 4) {
			u32 v = readl(base + o);

			if (v)
				seq_printf(s, "%s%03x=%x", c++ % 8 ? " " : c > 1 ? "\n" : "", o, v);
		}
	seq_printf(s, "\n%s", name);
}
static int look_show(struct seq_file *s, void *v)
{
	char name[8];
	int ch;

	mutex_lock(&lock);
	seq_printf(s, "step %u RAM %u", rd(CURRENT) / 1000, khz(mif + 0x100) / 2000);
	for (ch = 0; ch < 4; ch++) {
		sprintf(name, "end %d\n", ch);
		seq_printf(s, "\ncontroller %d\n", ch);
		block(s, "", smc[ch], control, ARRAY_SIZE(control));
		seq_printf(s, "PHY %d\n", ch);
		if (whole)
			block(s, name, phy[ch], all, ARRAY_SIZE(all));
		else
			block(s, name, phy[ch], known, ARRAY_SIZE(known));
	}
	mutex_unlock(&lock);
	return 0;
}
static int look_open(struct inode *i, struct file *f)
{
	return single_open_size(f, look_show, NULL, 128 * 1024);
}
static const struct file_operations look_ops = {
	.owner = THIS_MODULE, .open = look_open, .read = seq_read, .llseek = seq_lseek, .release = single_release,
};

static void s8step_exit(void)
{
	int i;

	if (ready) {
		remove_proc_entry("s8look", NULL);
		core_restore();
	}
#ifndef TEST
	if (sram)
		iounmap(sram);
	if (cmu)
		iounmap(cmu);
	if (mif)
		iounmap(mif);
	for (i = 0; i < 4; i++) {
		if (phy[i])
			iounmap(phy[i]);
		if (smc[i])
			iounmap(smc[i]);
	}
#else
	i = 0;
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
	{
		int i;

		for (i = 0; i < 4; i++)
			phy[i] = smc[i] = (void __iomem *)regs;
	}
}
#else
static void s8step_map(void)
{
	int i;

	for (i = 0; i < 4; i++) {
		smc[i] = ioremap(0x16030000 + i * 0x100000, 0x1000);
		phy[i] = ioremap(0x16050000 + i * 0x100000, 0x1000);
	}
	sram = ioremap(0x16500000, 0xb400);
	cmu = ioremap(0x15a80000, 0x2000);
	mif = ioremap(0x16000000, 0x1000);
}
#endif
static int __init s8step_init(void)
{
	int bad = -1;

	s8step_map();
	if (sram && cmu && mif && phy[0] && phy[1] && phy[2] && phy[3] && smc[0] && smc[1] && smc[2] && smc[3])
		bad = core_check();
	if (bad) {
		pr_err("s8step: not the table this was made for (%d), nothing was changed\n", bad);
		s8step_exit();
		return -ENODEV;
	}
	core_save();
	if (!proc_create("s8look", 0400, NULL, &look_ops))
		pr_err("s8step: no /proc/s8look\n");
	ready = true;
	return 0;
}
module_init(s8step_init);
module_exit(s8step_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Exynos 8895: RAM step with a clock of its own");

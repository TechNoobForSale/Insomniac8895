// SPDX-License-Identifier: GPL-2.0
/*
 * Insomniac S8 lab module, read-only. Writes to no register and no setting.
 *
 * /proc/insomniac_s8/acpm    the power firmware's SRAM (0x16500000), the part
 *                            that Samsung's own crash dump copies
 * /proc/insomniac_s8/ect     the bootloader's table of clocks, voltages and
 *                            RAM timings
 * /proc/insomniac_s8/clocks  the clock switches and dividers in front of the
 *                            CPU, GPU and RAM, with the clock they give now
 */
#include <linux/io.h>
#include <linux/kallsyms.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/vmalloc.h>
#include "../../drivers/soc/samsung/cal-if/cmucal.h"

#define ACPM_PHYS	0x16500000
#define ACPM_SIZE	0xB400
#define ECT_VA		(VMALLOC_START + 0xF6000000 + 0x02D00000)	/* as in ect_parser.c */
#define ECT_MAX		0x80000

extern unsigned int ra_recalc_rate(unsigned int id);

static struct proc_dir_entry *dir;
static void __iomem *sram;
static void *ect;		/* a copy, made with faults caught */
static size_t ect_len;

/* a page at a time, so a copy is complete up to a page that hangs */
static ssize_t acpm_read(struct file *f, char __user *ubuf, size_t n, loff_t *pos)
{
	loff_t start = *pos;
	size_t len, i;
	ssize_t ret;
	u32 *page;

	if (start < 0 || start >= ACPM_SIZE)
		return 0;
	len = min_t(size_t, SZ_4K, ACPM_SIZE - start);
	if (start & (SZ_4K - 1) || n < len)
		return -EINVAL;

	page = kzalloc(SZ_4K, GFP_KERNEL);
	if (!page)
		return -ENOMEM;
	for (i = 0; i < len / 4; i++)
		page[i] = __raw_readl(sram + start + i * 4);
	ret = copy_to_user(ubuf, page, len) ? -EFAULT : len;
	if (ret > 0)
		*pos += ret;
	kfree(page);

	return ret;
}

static ssize_t ect_read(struct file *f, char __user *ubuf, size_t n, loff_t *pos)
{
	return simple_read_from_buffer(ubuf, n, pos, ect, ect_len);
}

/* clock units that are never switched off: the top one, the crossbar, the RAM */
static bool always_on(unsigned int paddr)
{
	switch (paddr & ~0x7fff) {
	case 0x15a80000:	/* CMU */
	case 0x15810000:	/* CORE */
	case 0x16000000:	/* MIF */
		return true;
	}
	return false;
}

static int clocks_show(struct seq_file *s, void *v)
{
	static const unsigned int types[] = { PLL_TYPE, MUX_TYPE, DIV_TYPE };
	int t, i, size;

	for (t = 0; t < ARRAY_SIZE(types); t++) {
		size = cmucal_get_list_size(types[t]);
		for (i = 0; i < size; i++) {
			struct cmucal_clk *clk = cmucal_get_node(types[t] | i);
			void __iomem *reg;

			if (!clk || !clk->name || !always_on(clk->paddr))
				continue;
			reg = types[t] == PLL_TYPE ? clk->pll_con0 : clk->offset;
			if ((unsigned long)reg < VMALLOC_START || (unsigned long)reg >= VMALLOC_END)
				continue;
			seq_printf(s, "%-40s %08x %08x %u\n", clk->name, clk->paddr,
				   __raw_readl(reg), ra_recalc_rate(clk->id));
		}
	}

	return 0;
}

static int clocks_open(struct inode *inode, struct file *file)
{
	return single_open_size(file, clocks_show, NULL, SZ_64K);
}

static const struct file_operations acpm_fops = {
	.owner = THIS_MODULE, .read = acpm_read, .llseek = default_llseek,
};

static const struct file_operations ect_fops = {
	.owner = THIS_MODULE, .read = ect_read, .llseek = default_llseek,
};

static const struct file_operations clocks_fops = {
	.owner = THIS_MODULE, .open = clocks_open, .read = seq_read,
	.llseek = seq_lseek, .release = single_release,
};

static int __init lab_init(void)
{
	phys_addr_t *psize = (void *)kallsyms_lookup_name("ect_size");
	u32 head[3] = { 0 };

	if (!of_machine_is_compatible("samsung,exynos8895"))
		return -ENODEV;

	/* sign, version, total size */
	if (!probe_kernel_read(head, (void *)ECT_VA, sizeof(head)) && !memcmp(head, "PARA", 4)) {
		ect_len = psize && *psize ? *psize : head[2];
		if (ect_len > ECT_MAX)
			ect_len = ECT_MAX;
		ect = vzalloc(ect_len);
		if (ect && probe_kernel_read(ect, (void *)ECT_VA, ect_len))
			pr_info("insomniac_s8: ect only partly readable\n");
	}
	sram = ioremap(ACPM_PHYS, ACPM_SIZE);
	if (!sram) {
		vfree(ect);
		return -ENOMEM;
	}
	pr_info("insomniac_s8: ect 0x%zx bytes, header says 0x%x\n", ect ? ect_len : 0, head[2]);

	dir = proc_mkdir("insomniac_s8", NULL);
	if (!dir) {
		iounmap(sram);
		vfree(ect);
		return -ENOMEM;
	}
	proc_create("acpm", 0400, dir, &acpm_fops);
	proc_create("clocks", 0400, dir, &clocks_fops);
	if (ect)
		proc_create("ect", 0400, dir, &ect_fops);

	return 0;
}

static void __exit lab_exit(void)
{
	remove_proc_subtree("insomniac_s8", NULL);
	iounmap(sram);
	vfree(ect);
}

module_init(lab_init);
module_exit(lab_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Insomniac S8 lab, read-only");

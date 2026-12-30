/*
 * Emulator only (tools/qemu_boot.py), never on a phone: stands in for the power
 * chip, so that the RAM and INT drivers of the 8895 start in QEMU with the tables
 * of a phone (/ect.bin). Prints what the drivers send. Symbols that kallsyms
 * doesn't have come from System.map as parameters.
 */
#include <linux/module.h>
#include <linux/kallsyms.h>
#include <linux/vmalloc.h>
#include <linux/fs.h>
#include <linux/notifier.h>
#include <linux/reboot.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <asm/insn.h>
#include "../../../drivers/soc/samsung/acpm/acpm.h"
#include "../../../drivers/soc/samsung/acpm/acpm_ipc.h"

static unsigned long ect_address, reboot_list, driver;
module_param(ect_address, ulong, 0400);
module_param(reboot_list, ulong, 0400);
module_param(driver, ulong, 0400);

static unsigned int rate[2] = { 1794000, 667000 }, limit[2] = { 1794000, 667000 }, rows[16], nrows;
static int sends;
static u8 *sram;		/* /acpm.bin, the power chip's memory */
static u32 volt667 = 793750, volt_now = 793750;
#define SRAM(o) (*(u32 *)(sram + (o)))

static int f_request(struct device_node *np, void *h, unsigned int *id, unsigned int *size) { *id = 1; *size = 4; return 0; }
static int f_send(unsigned int ch, struct ipc_config *c)
{
	unsigned int *m = c->cmd;

	sends++;
	if (m[2] == 4) {
		limit[m[0] & 1] = m[1];
		if ((m[0] & 1) == 0)
			pr_info("T: chip: RAM limit %u\n", m[1]);
	} else if (m[2] == 5 && m[3] > 2) {
		if (m[0] < 16) rows[m[0]] = m[1];
		pr_info("T: chip: row %u RAM %u INT %u\n", m[0], m[1], m[3]);
	} else if (m[2] == 5 && m[3] == 1) {
		nrows = m[0];
		pr_info("T: chip: %u rows, RAM starts at %u\n", m[0], m[1]);
	} else {
		pr_info("T: chip: %x %u %u %u\n", m[0], m[1], m[2], m[3]);
	}
	return 0;
}
static unsigned long f_max(unsigned int id) { return id & 1 ? 667000 : 1794000; }
static unsigned long f_min(unsigned int id) { return id & 1 ? 107000 : 208000; }
static unsigned long f_get(unsigned int id) { return rate[id & 1]; }
static int f_set(unsigned int id, unsigned long r)
{
	int i, known = id & 1;

	for (i = 0; i < nrows; i++)
		known |= rows[i] == r;
	if (!(id & 1) || !known || r > limit[id & 1])
		pr_info("T: chip: %s %u -> %lu%s%s\n", id & 1 ? "INT" : "RAM", rate[id & 1], r,
			known ? "" : " BAD: unknown row", r > limit[id & 1] ? " BAD: above the limit" : "");
	if (!(id & 1) && r > 1794000 && rate[1] < 667000)
		pr_info("T: BAD: INT is only at %u\n", rate[1]);
	rate[id & 1] = r;
	if (id & 1) {
		volt_now = r == 667000 ? volt667 : 775000;
		return 0;
	}
	if (sram) {
		int row = r == 2080000 ? 0 : r == 2002000 ? 1 : r == 1794000 ? 2 : -1;
		u32 bar = 0;

		SRAM(0x8f48) = r;
		if (row >= 0)
			bar = (SRAM(0x953c + 4 * (SRAM(0x956c + 4 * row) >> 8 & 0xff)) >> 16) * 13 / 4;
		pr_info("T: chip: crossbar %u, INT %u at %u uV%s\n", bar, rate[1], volt_now,
			bar > 933 && volt_now < 850000 ? " BAD: too little" : "");
	}
	return 0;
}
static void f_nothing(void) { }
static u32 f_get_voltage(int id, u32 r) { return volt667; }
static void f_update(int id, int r, int volt)
{
	u32 (*real)(u32) = (void *)kallsyms_lookup_name("insomniac_int_voltage");

	volt667 = real(volt);
	pr_info("T: chip: table INT %d = %u uV\n", r, volt667);
}
/* echo 700000 > .../int_uv: an undervolt from an app */
static int int_uv(const char *val, const struct kernel_param *kp) { f_update(1, 667000, simple_strtoul(val, NULL, 0)); return 0; }
static const struct kernel_param_ops uv_ops = { .set = int_uv };
module_param_cb(int_uv, &uv_ops, NULL, 0200);
static void __iomem *f_ioremap(phys_addr_t at, size_t size, pgprot_t prot)
{
	void __iomem *(*real)(phys_addr_t, size_t, pgprot_t, void *) = (void *)kallsyms_lookup_name("__ioremap_caller");

	return at == 0x16500000 ? (void __iomem *)sram : real(at, size, prot, __builtin_return_address(0));
}

static int redirect(const char *name, void *to)
{
	int (*patch)(void *, u32) = (void *)kallsyms_lookup_name("aarch64_insn_patch_text_nosync");
	u32 *at = (void *)kallsyms_lookup_name(name);
	u64 t = (u64)to;

	if (!at)
		return pr_err("T: BAD: no %s\n", name), -ENOENT;
	patch(at + 2, (u32)t);
	patch(at + 3, t >> 32);
	patch(at + 1, 0xd61f0200);	/* br x16 */
	patch(at, 0x58000050);		/* ldr x16, +8 */
	return 0;
}

/* echo restart > .../action: what a restart tells the drivers */
static int action(const char *val, const struct kernel_param *kp)
{
	struct blocking_notifier_head *h = (void *)reboot_list;
	struct notifier_block *n;

	for (n = h->head; n; n = n->next) {
		char s[KSYM_NAME_LEN];

		sprint_symbol_no_offset(s, (unsigned long)n->notifier_call);
		if (!strcmp(s, "exynos_devfreq_reboot_notifier"))
			pr_info("T: restart notifier %d\n", n->notifier_call(n, SYS_RESTART, NULL));
	}
	return 0;
}
static const struct kernel_param_ops ops = { .set = action };
module_param_cb(action, &ops, NULL, 0200);

static int __init fake_init(void)
{
	int (*parse)(void) = (void *)kallsyms_lookup_name("ect_parse_binary_header");
	struct file *f = filp_open("/ect.bin", O_RDONLY, 0);
	void *buf = vzalloc(0x10000);
	int n = IS_ERR(f) ? -1 : kernel_read(f, 0, buf, 0x10000);

	redirect("acpm_ipc_request_channel", f_request);
	redirect("acpm_ipc_send_data", f_send);
	redirect("cal_dfs_get_max_freq", f_max);
	redirect("cal_dfs_get_min_freq", f_min);
	redirect("cal_dfs_get_rate", f_get);
	redirect("cal_dfs_set_rate", f_set);
	redirect("bts_update_scen", f_nothing);
	redirect("ect_init_map_io", f_nothing);
	redirect("fvmap_get_voltage", f_get_voltage);
	redirect("update_fvmap", f_update);
	redirect("__ioremap", f_ioremap);
	f = filp_open("/acpm.bin", O_RDONLY, 0);
	if (!IS_ERR(f)) {
		sram = vzalloc(0xb400);
		pr_info("T: acpm.bin %d bytes\n", kernel_read(f, 0, sram, 0xb400));
	}
	*(phys_addr_t *)ect_address = (phys_addr_t)buf;
	pr_info("T: ect.bin %d bytes, parsed %d\n", n, parse());

	/* at boot it found no tables, so it left again. Once more, the same way */
	n = __platform_driver_probe((void *)driver, (void *)kallsyms_lookup_name("exynos_devfreq_probe"), THIS_MODULE);
	pr_info("T: driver start %d\n", n);
	return 0;
}
module_init(fake_init);
MODULE_LICENSE("GPL");

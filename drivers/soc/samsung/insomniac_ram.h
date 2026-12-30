/*
 * Exynos 8895: the RAM steps 2002 and 2080 and the crossbar's clock, written into
 * the power chip's tables. rd(offset) and wr(offset, value) come from the file that
 * includes this, offsets count from the start of the power chip's memory
 * (0x16500000). insomniac/tests/ram_steps runs the same code on the PC.
 *
 * Samsung switched 2002 and 2093 off, so the bootloader does not train the RAM for
 * them, and they move the crossbar to another source with 1066 MHz, which freezes
 * the phone. Timings and mode registers of the two steps are fine. The rest comes from
 * 1794, the fastest step that was trained: the corrections of the data lines, the MHz
 * the PHY was trained at (any other number there freezes the phone) and the source of
 * the crossbar's clock.
 *
 * 2093 itself freezes too, at once and at any voltage, while 2080 passed. So the upper
 * step keeps 2093's timings and gets the clock of 2080. Its name in the tables of the
 * power chip and the drivers changes with it (include/soc/samsung/insomniac_ram.h).
 *
 * The crossbar connects the CPU and the GPU with the RAM. Its source at 1794 is a
 * PLL that nothing else uses. The table has unused settings for it: the first one
 * gets the faster clock, and the three upper steps point to it.
 */
#define RAM_PLL(row)	(0x9500 + 4 * (row))	/* 26 MHz * (M << 16) / (P << 8), RAM = half of it */
#define BAR_PLL(n)	(0x953c + 4 * (n))	/* the same for the crossbar, 0 = stock */
#define RAM_SOURCE(row)	(0x956c + 4 * (row))	/* byte 1: which BAR_PLL, byte 2: source */
#define RAM_WAIT(row)	(0x9ac8 + 4 * (row))	/* clocks per us: crossbar, RAM / 2 << 16 */
#define RAM_PHY(row)	(0xa600 + 0x20 * (row))	/* bits 20-31: MHz, 16-19: read latency */
#define RAM_READ(ch, row)	(0xab00 + 0x22c * (ch) + 0x144 + 4 * (row))	/* corrections: upper half */
#define RAM_WRITE(ch, row)	(0xab00 + 0x22c * (ch) + 0x178 + 4 * (row))

#define TRAINED		2			/* 1794 */
#define RAM_PLL_2080	(480 << 16 | 3 << 8)
#define BAR_STOCK	933
#define BAR_MIN		936
#define BAR_MAX		1040			/* 1066 froze the phone at 850 mV */
#define BAR_STEP	13

/* added to the write corrections of 1794, for 2080 and 2002 */
static const int write_shift[TRAINED] = { 0, 0 };

/* 0 if this is the untouched table of an Exynos 8895 */
static int ram_check(void)
{
	static const u32 pll[] = { 0x01e30300, 0x01ce0300, 0x019e0300 }, mhz[] = { 2093, 2002, 1794 };
	int i, ch;

	if (rd(0x9400) != 0x02040c00 || rd(0x9400 + 20) != 0x016c019c)
		return 1;
	for (i = 0; i <= TRAINED; i++)
		if (rd(RAM_PLL(i)) != pll[i] || rd(RAM_PHY(i)) >> 20 != mhz[i] ||
		    rd(RAM_SOURCE(i)) != (i | (i == TRAINED) << 16))
			return 2 + i;
	if (rd(BAR_PLL(0)) != 0x011f0400 || rd(BAR_PLL(1)) != 0x011f0400)
		return 5;
	for (ch = 0; ch < 4; ch++)
		for (i = 0; i < TRAINED; i++)
			if (rd(RAM_READ(ch, i)) >> 16 || rd(RAM_WRITE(ch, i)) >> 16)
				return 6;
	return 0;
}

static int bar_valid(int mhz)
{
	return mhz == BAR_STOCK || (mhz >= BAR_MIN && mhz <= BAR_MAX && mhz % BAR_STEP == 0);
}

/* Only while the RAM is below 1794: the steps from there on read these words. */
static void bar_write(int mhz)
{
	int i, fast = mhz != BAR_STOCK;

	if (fast)
		wr(BAR_PLL(1), (u32)(mhz * 4 / 13) << 16 | 4 << 8);
	for (i = 0; i <= TRAINED; i++) {
		wr(RAM_WAIT(i), (rd(RAM_WAIT(i)) & 0xffff0000) | (mhz < 1000 ? mhz : 1000));
		wr(RAM_SOURCE(i), i | fast << 8 | 1 << 16);
	}
}

/* Once, before the first switch to one of the two steps. */
static void ram_write_steps(void)
{
	int i, ch;

	for (i = 0; i < TRAINED; i++) {
		wr(RAM_PHY(i), (rd(RAM_PHY(TRAINED)) & ~0xf0000) | (rd(RAM_PHY(i)) & 0xf0000));
		wr(RAM_WAIT(i), 1000 << 16 | BAR_STOCK);
		for (ch = 0; ch < 4; ch++) {
			u32 w = rd(RAM_WRITE(ch, TRAINED));
			u32 a = ((w >> 16) + write_shift[i]) & 0xff, b = ((w >> 24) + write_shift[i]) & 0xff;

			wr(RAM_READ(ch, i), (rd(RAM_READ(ch, i)) & 0xffff) | (rd(RAM_READ(ch, TRAINED)) & 0xffff0000));
			wr(RAM_WRITE(ch, i), (rd(RAM_WRITE(ch, i)) & 0xffff) | a << 16 | b << 24);
		}
	}
	wr(RAM_PLL(0), RAM_PLL_2080);
	bar_write(BAR_STOCK);
}

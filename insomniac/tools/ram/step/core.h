/*
 * What s8step.ko does to the power chip's tables. test.c runs the same code on
 * a copy of that memory. rd(offset) / wr(offset, value) come from the user of
 * this file, offsets count from the start of the memory (0x16500000).
 *
 * The RAM steps 2093 and 2002 exist in the tables, but Samsung switched them
 * off, so the bootloader never trained them: their data line corrections are
 * empty, and their PHY word names a speed the PHY was not trained at. They also
 * move the crossbar to another clock source, 933 to 1066 MHz, and with that the
 * phone froze at the switch. So the slot of 2002 gets a copy of the trained 1794
 * step, and from there the RAM's and the crossbar's clock go up one at a time.
 */
#define CURRENT		0x8f48		/* kHz of the step the RAM is at */
#define FVMAP		0x9400		/* clocks: the first header is the RAM's */
#define PLL(row)	(0x9500 + 4 * (row))	/* M << 16 | P << 8 | S */
#define PLL_BAR(n)	(0x953c + 4 * (n))	/* settings of the crossbar's clock source, 0 = stock, 1 is unused */
#define SOURCE(row)	(0x956c + 4 * (row))	/* byte 1: which PLL_BAR, byte 2: source of the crossbar */
#define WAIT(row)	(0x9ac8 + 4 * (row))	/* clocks per microsecond for the switch */
#define TIMING(row)	(0x9c20 + 0x70 * (row))	/* controller */
#define TIMING_WORDS	28
#define TRAIN_SWITCH(row)	(TIMING(row) + 4 * 20)
#define TRAIN_TIMER(row)	(TIMING(row) + 4 * 26)
#define PHY(row)	(0xa600 + 0x20 * (row))	/* bits 20-31: MHz, 16-19: read latency */
#define MODE(row)	(0xa7c0 + 0x20 * (row))	/* the RAM's own mode registers */
#define MODE_WORDS	8
/* corrections: upper half of a word, one block for each of the four channels */
#define READ_CORR(ch, row)	(0xab00 + 0x22c * (ch) + 0x144 + 4 * (row))
#define WRITE_CORR(ch, row)	(0xab00 + 0x22c * (ch) + 0x178 + 4 * (row))

#define SLOT	1		/* 2002 */
#define GOOD	2		/* 1794, the fastest one that was trained */

static u32 old_pll, old_bar, old_source, old_wait, old_phy, old_phy2, old_timing[2][TIMING_WORDS], old_mode[2][MODE_WORDS];
static u32 old_rcorr[4], old_wcorr[4];

/* 0 if this is the untouched table of an Exynos 8895 */
static int core_check(void)
{
	static const u32 pll[] = { 0x01e30300, 0x01ce0300, 0x019e0300 }, mhz[] = { 2093, 2002, 1794 };
	int i, ch;

	if (rd(FVMAP) != 0x02040c00 || (rd(FVMAP + 20) & 0xffff) != 0x019c || (rd(FVMAP + 20) >> 16) != 0x016c)
		return 1;
	for (i = 0; i < 3; i++)
		if (rd(PLL(i)) != pll[i] || rd(PHY(i)) >> 20 != mhz[i] || rd(SOURCE(i)) != (i | (i == 2) << 16))
			return 2 + i;
	if (rd(PLL_BAR(0)) != 0x011f0400 || rd(PLL_BAR(1)) != 0x011f0400)
		return 6;
	/* what "train" and "gate" change */
	if (rd(TRAIN_SWITCH(SLOT)) != 0x300 || rd(TRAIN_TIMER(SLOT)) != 0xc0000300 || rd(PHY(SLOT) + 8) != 0x40004070)
		return 7;
	for (ch = 0; ch < 4; ch++)
		if (rd(READ_CORR(ch, SLOT)) >> 16 || rd(WRITE_CORR(ch, SLOT)) >> 16)
			return 5;
	return 0;
}
static void core_save(void)
{
	int i, r;

	old_pll = rd(PLL(SLOT));
	old_bar = rd(PLL_BAR(1));
	old_source = rd(SOURCE(SLOT));
	old_wait = rd(WAIT(SLOT));
	old_phy = rd(PHY(SLOT));
	old_phy2 = rd(PHY(SLOT) + 8);
	for (r = 0; r < 2; r++) {
		for (i = 0; i < TIMING_WORDS; i++)
			old_timing[r][i] = rd(TIMING(r) + 4 * i);
		for (i = 0; i < MODE_WORDS; i++)
			old_mode[r][i] = rd(MODE(r) + 4 * i);
	}
	for (i = 0; i < 4; i++) {
		old_rcorr[i] = rd(READ_CORR(i, SLOT));
		old_wcorr[i] = rd(WRITE_CORR(i, SLOT));
	}
}
static void core_restore(void)
{
	int i;

	wr(PLL(SLOT), old_pll);
	wr(SOURCE(SLOT), old_source);
	wr(PLL_BAR(1), old_bar);
	wr(WAIT(SLOT), old_wait);
	wr(PHY(SLOT), old_phy);
	wr(PHY(SLOT) + 8, old_phy2);
	for (i = 0; i < TIMING_WORDS; i++)
		wr(TIMING(SLOT) + 4 * i, old_timing[SLOT][i]);
	for (i = 0; i < MODE_WORDS; i++)
		wr(MODE(SLOT) + 4 * i, old_mode[SLOT][i]);
	for (i = 0; i < 4; i++) {
		wr(READ_CORR(i, SLOT), old_rcorr[i]);
		wr(WRITE_CORR(i, SLOT), old_wcorr[i]);
	}
}
/*
 * clock	MHz, 1794 to 2093 in steps of 13 (the clock source runs at 26 MHz * M / 3)
 * timing	whose timings: 1794, 2002 or 2093
 * bar		crossbar: 933 = as at 1794, 936 to 1170 in steps of 13 = the same source with a
 *		faster clock (26 MHz * M / 8), 0 = Samsung's other source for this slot, 1066
 * corr		added to the write corrections of 1794
 * train	when the controller lets the PHY find the read data again: 2 = at the switch
 *		and every 10 ms, like Samsung from 1352 up, 1 = only at the switch, like at 1014,
 *		0 = never, like at 845
 * gate		moves the opening for read data by whole clocks, 0 to 7 later, 8 + n = n earlier
 *		(names from the Exynos 8890's source, not proven here)
 *
 * The MHz number in the PHY word always stays 1794, the speed it was trained at. With
 * 2002 there the phone froze at once, the same as on two other Exynos.
 */
static int core_set(int clock, int timing, int bar, int corr, int train, int gate)
{
	int from = timing == 1794 ? GOOD : timing == 2002 ? 1 : timing == 2093 ? 0 : -1, i;
	u32 v;

	if (clock < 1794 || clock > 2093 || clock % 13 || from < 0 || (bar && bar != 933 && (bar < 936 || bar > 1170 || bar % 13)) || corr < -12 || corr > 12 ||
	    train < 0 || train > 2 || gate < 0 || gate > 15)
		return -1;
	wr(PLL(SLOT), clock * 3 / 13 << 16 | 3 << 8);
	wr(PLL_BAR(1), bar > 933 ? bar * 4 / 13 << 16 | 4 << 8 : old_bar);
	wr(SOURCE(SLOT), SLOT | (bar > 933) << 8 | !!bar << 16);
	wr(WAIT(SLOT), (bar && bar < 1000 ? bar : 1000) | (clock / 2 > 1000 ? 1000 : clock / 2) << 16);
	for (i = 0; i < TIMING_WORDS; i++)
		wr(TIMING(SLOT) + 4 * i, from == GOOD ? rd(TIMING(GOOD) + 4 * i) : old_timing[from][i]);
	if (train < 2)
		wr(TRAIN_TIMER(SLOT), 0x40000000);
	if (train < 1)
		wr(TRAIN_SWITCH(SLOT), 0);
	for (i = 0; i < MODE_WORDS; i++)
		wr(MODE(SLOT) + 4 * i, from == GOOD ? rd(MODE(GOOD) + 4 * i) : old_mode[from][i]);
	/* the read latency belongs to the timings */
	v = rd(PHY(GOOD));
	if (from != GOOD)
		v = (v & ~0xf0000) | (old_phy & 0xf0000);
	wr(PHY(SLOT), v);
	wr(PHY(SLOT) + 8, (old_phy2 & ~0xf00) | gate << 8);
	for (i = 0; i < 4; i++) {
		u32 r = rd(READ_CORR(i, GOOD)), w = rd(WRITE_CORR(i, GOOD));
		int a = (signed char)(w >> 16) + corr, b = (signed char)(w >> 24) + corr;

		wr(READ_CORR(i, SLOT), (old_rcorr[i] & 0xffff) | (r & 0xffff0000));
		wr(WRITE_CORR(i, SLOT), (old_wcorr[i] & 0xffff) | (u32)(a & 0xff) << 16 | (u32)(b & 0xff) << 24);
	}
	return 0;
}

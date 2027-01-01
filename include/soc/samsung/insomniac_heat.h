#ifndef __INSOMNIAC_HEAT_H
#define __INSOMNIAC_HEAT_H

/*
 * Insomniac: when the heat limit of the CPU and the GPU steps the clocks down and up.
 * Only arithmetic, insomniac/tests/heat runs it on a PC.
 *
 * Down: as soon as the next check would be at or over the limit, going by the rise
 * since the last one, and more steps at once the further it is over. While it stays
 * too hot without rising, one more step every HEAT_WAIT_DOWN ms, so that the last
 * step has time to show.
 * Up: every HEAT_WAIT_UP ms while it is HEAT_MARGIN below the limit, one step and one
 * more for every 8 C that are left.
 */
#define HEAT_MARGIN	5	/* C */
#define HEAT_WAIT_DOWN	25	/* ms */
#define HEAT_WAIT_UP	100	/* ms */

struct heat {
	int last;		/* C at the last check, 0: none yet */
	int waited;		/* ms since the last step */
};

/* steps to go: > 0 down, < 0 up */
static inline int heat_steps(struct heat *h, int temp, int limit, int ms)
{
	int rise = h->last ? temp - h->last : 0;
	int next = temp + (rise > 0 ? rise : 0);
	int steps = 0;

	h->last = temp;
	if (h->waited < 1000)
		h->waited += ms;

	if (next >= limit && (rise > 0 || (rise == 0 && h->waited >= HEAT_WAIT_DOWN)))
		steps = 1 + (next - limit) / 4;
	else if (temp >= limit && h->waited >= 2 * HEAT_WAIT_DOWN)
		steps = 1;
	else if (temp <= limit - HEAT_MARGIN && h->waited >= HEAT_WAIT_UP)
		steps = -1 - (limit - HEAT_MARGIN - temp) / 8;

	if (steps)
		h->waited = 0;
	return steps;
}

/*
 * The limit after that many steps. table: rising, n steps. 0 stands for no limit,
 * which is what it gets to at the user's own maximum.
 */
static inline unsigned int heat_limit(const unsigned int *table, int n, unsigned int limit,
				      unsigned int user_max, int *steps)
{
	int i = n - 1;

	if (!limit || limit > user_max)
		limit = user_max;
	while (i > 0 && table[i] > limit)
		i--;
	for (; *steps > 0 && i > 0; (*steps)--)
		i--;
	for (; *steps < 0 && i < n - 1; (*steps)++)
		i++;
	return table[i] >= user_max ? 0 : table[i];
}

#endif

#ifndef __INSOMNIAC_RAM_H
#define __INSOMNIAC_RAM_H

/*
 * The top step runs at 2080 MHz (kHz). Samsung's table calls it 2093, but at that clock
 * the phone freezes. The tables of the power chip and the drivers get the real number.
 */
#define INSOMNIAC_RAM_TOP	2080000
#define INSOMNIAC_RAM_TOP_OLD	2093000

u32 insomniac_ram_init(void);
u32 insomniac_int_voltage(u32 uv);
int exynos_devfreq_ram_max(u32 freq);	/* in exynos-devfreq.c */

#endif

/*
 * Runs the kernel's insomniac_ram.h on a copy of the power chip's memory.
 *	test <memory of a phone> <out> <crossbar MHz>
 * The copy is Samsung's, it is not part of this repository.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint32_t u32;
static unsigned char m[0xb400], old[0xb400];
static u32 rd(u32 a) { u32 v; if (a & 3 || a >= sizeof(m)) abort(); memcpy(&v, m + a, 4); return v; }
static void wr(u32 a, u32 v) { if (a & 3 || a >= sizeof(m)) abort(); memcpy(m + a, &v, 4); }
#include "../../../drivers/soc/samsung/insomniac_ram.h"

int main(int argc, char **argv)
{
	FILE *f = fopen(argv[1], "rb");
	int n = 0, i, mhz = atoi(argv[3]);

	if (!f || fread(m, 1, sizeof(m), f) != sizeof(m))
		return puts("no memory file"), 1;
	memcpy(old, m, sizeof(m));
	if (ram_check())
		return printf("check %d\n", ram_check()), 1;
	ram_write_steps();
	if (!bar_valid(mhz))
		return puts("crossbar refused"), 2;
	bar_write(1040);
	bar_write(mhz);
	for (i = 0; i < sizeof(m); i += 4)
		if (memcmp(m + i, old + i, 4)) {
			u32 a, b;

			memcpy(&a, old + i, 4);
			memcpy(&b, m + i, 4);
			printf("%04x %08x -> %08x\n", i, a, b);
			n++;
		}
	printf("%d words, check afterwards %d\n", n, ram_check());
	f = fopen(argv[2], "wb");
	fwrite(m, 1, sizeof(m), f);
	fclose(f);
	return 0;
}

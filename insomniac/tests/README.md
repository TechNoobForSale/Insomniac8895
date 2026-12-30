# Tests on the PC

- `dm/run.sh`: runs the kernel's own `exynos-dm.c` with the tables of the 8895 and two million random requests, and checks the RAM step that comes out of each one.
- `ram_steps/test.c`: runs the kernel's `insomniac_ram.h` on a copy of the power chip's memory. The result has to match what `tools/ram/step` writes, which ran on a phone.
- `ram_limit/`: starts the real RAM and INT drivers in QEMU and moves `max_freq` and `min_freq`. `fakemif.c` stands in for the power chip and prints what the drivers send to it. It needs the ECT table of a phone as `/ect.bin` in the start archive and a copy of its power chip's memory as `/acpm.bin` (both Samsung's, not part of this repository), the nodes `exynos-dm`, `devfreq_mif` and `devfreq_int` of the phone's device tree in `tools/qemu_s8.dts`, and `init` with the three addresses filled in from `System.map`. A line with `BAD` is a mistake.

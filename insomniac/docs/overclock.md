# How the RAM and crossbar overclock works, and how to do it again

This is for people who want to build it into another Exynos 8895 kernel (S8, S8+, Note 8), check it on their own phone, or try the method on a similar chip. To only use it, see the [README](../../README.md).

Result on one SM-G950F: RAM 1794 to **2080 MHz** at 900 mV, crossbar 933 to **1040 MHz** at 850 mV. Other chips can need more voltage or hold less.

> Wrong values freeze the phone or write wrong data into the RAM, and that can end up on the storage. Back up first, boot at stock clocks, and never make an untested step the boot default.

## 1. Who sets the clock

- Linux does not switch the RAM itself. It asks a small power chip (ACPM), whose program and tables lie in memory at `0x16500000`, `0xB400` bytes long. **Linux can write there**, and the chip reads the tables again at every switch. That is the whole way in.
- All offsets below count from `0x16500000`. They belong to the firmware of this phone. `ram_check()` compares the known words first and changes nothing if one is different. Keep that check.
- The RAM has 12 rows (steps). Row 0 = 2093, 1 = 2002, 2 = 1794 MHz. Samsung left 2093 and 2002 in the tables but switched them off.
- The crossbar is the junction between CPU, GPU and RAM (`CLKCMU_CORE_BUS`). Its clock is part of the RAM's row, so it changes together with the RAM. INT is something else (storage, video, 2D) and does not limit the RAM.

## 2. The tables

| Offset | What it is |
|---|---|
| `0x9500 + 4*row` | RAM clock: `M << 16 \| P << 8`. MHz = 26 * M / P / 2. Stock M = 483, 462, 414 with P = 3 |
| `0x956c + 4*row` | Crossbar: byte 2 = which source, byte 1 = which setting of that source |
| `0x953c + 4*n` | Settings of source 1, same format. MHz = 26 * M / P / 2. n = 0 is stock (287, 4 = 933 MHz), 1 to 4 are unused |
| `0x9ac8 + 4*row` | Clocks per microsecond for the switch: crossbar in the lower half, RAM / 2 in the upper half, both at most 1000 |
| `0x9c20 + 0x70*row` | Timings of the RAM controller, 28 words |
| `0xa600 + 0x20*row` | PHY: bits 20 to 31 = MHz, bits 16 to 19 = read latency |
| `0xa7c0 + 0x20*row` | The RAM's own mode registers, 8 words |
| `0xab00 + 0x22c*channel + 0x144 + 4*row` | Read corrections from the training, upper half of the word, 4 channels |
| `0xab00 + 0x22c*channel + 0x178 + 4*row` | Write corrections, the same way |

## 3. Why Samsung's fast rows freeze

1. **They were never trained.** The bootloader measures small corrections for every RAM step and skips the two that are switched off, so theirs are all zero.
2. **The MHz number in the PHY word.** It has to stay at 1794, the speed the PHY was trained at. With the real number there, the phone freezes at once, even at 2002.
3. **They move the crossbar** to source 0 with 1066 MHz. That froze the phone too.

Their controller timings and mode registers are fine and stay in use.

## 4. The recipe

[`drivers/soc/samsung/insomniac_ram.h`](../../drivers/soc/samsung/insomniac_ram.h) does exactly this, before the RAM's driver tells the power chip its steps.

**RAM**, for rows 0 and 1:

1. Keep the row's own timings, mode registers and read latency.
2. Copy the PHY word of 1794, except the read latency (bits 16 to 19).
3. Copy the read and write corrections of 1794, for all four channels.
4. Set row 0 to M = 480, P = 3: 26 * 480 / 3 / 2 = **2080 MHz**. Row 1 stays at 2002.
5. Give both rows 900 mV.

**Crossbar**, only while the RAM is below 1794 and INT below 667:

1. Write the new clock into the unused setting 1 of source 1: M = MHz * 4 / 13, P = 4. For **1040 MHz** that is M = 320.
2. Point rows 0, 1 and 2 to source 1, setting 1. Nothing else uses this source.
3. Correct the "clocks per microsecond" words.
4. Voltage: the crossbar hangs on INT's supply. INT's 667 step gets 850 mV, and the RAM steps from 1794 up have to ask for INT 667.

A change counts from the next switch to that row.

## 5. What the kernel needs around it

| File | Change |
|---|---|
| `drivers/soc/samsung/insomniac_ram.c`, `.h` | Writes the tables, the files in `/sys/kernel/insomniac`, the start after 120 seconds, the crash check |
| `include/soc/samsung/insomniac_ram.h` | The name of the top step, 2080 instead of 2093 |
| `drivers/devfreq/exynos/exynos8895_bus_mif.c` | Calls `insomniac_ram_init()`, keeps 1794 as the maximum at boot |
| `drivers/devfreq/exynos/exynos-devfreq.c`, `drivers/devfreq/devfreq.c` | The steps above 1794 can be chosen, `max_freq` and `min_freq` can be written |
| `drivers/soc/samsung/cal-if/fvmap.c` | The 900 mV, the new name, the crossbar's voltage |
| `drivers/soc/samsung/exynos-dm.c` | Requests for "the fastest RAM" mean the new maximum, RAM 1794 and up ask for INT 667 |

To see it as patches: `git show 4d58cd242` (steps can be chosen) and `git show 404817865` (the overclock itself). Both are needed.

## 6. How to find the limits of a phone

Change one thing at a time, and go up in small steps. That is how the numbers here were found.

1. **Read only.** [`insomniac/lab`](../lab) is a module that copies the power chip's memory and the clock switches. Compare the words with the table above. Don't publish the copy, it is Samsung's.
2. **Try steps without a new kernel each time.** [`insomniac/tools/ram/step`](../tools/ram/step) turns the 2002 row into a copy of 1794 and raises the RAM and the crossbar apart from each other. Every restart brings the stock tables back. It needs **stock tables**, so it refuses kernel 1.0 and newer: build the kernel and the tools from commit `a3602cd49`. Put `s8_step.sh`, `s8step.ko` and `s8ram` in one folder and run as root:

   ```
   sh s8_step.sh
   ```

   It tries an exact copy of 1794 first, then the crossbar alone (26 MHz at a time), the RAM alone, and both together. Each step is noted before it is tried. After a freeze, restart and run it again: it goes on without that step.
3. **Check for wrong data, not only for freezes.** `s8ram check <MHz> <seconds>` loads CPU and GPU together and compares what comes back.
4. **Check the finished kernel** with [`s8_ram.sh`](../tools/ram/s8_ram.sh), then with a real 3D load such as 3DMark. A short memory test alone is not enough.

`insomniac/lab`, `step` and the kernel have to be built from the same source. `s8ram.c` names its build command in its first lines.

## 7. What was tried on this phone

| Setting | Result |
|---|---|
| RAM 2002, crossbar 1040 | 60 s, 1031 GB checked, 0 wrong |
| **RAM 2080, crossbar 1040** | **60 s, 1068 GB checked, 0 wrong, 3DMark Slingshot passed** |
| RAM 2093 at 900 and 950 mV | Freezes at once, also with the PHY's periodic training off |
| Crossbar 1066 at 850 mV, from both sources | Freezes at once |
| Real MHz number in the PHY word | Freezes at once |

Not tried: the crossbar above 1040 with more voltage, more voltage for the RAM chips themselves, and the lowest voltages that hold 2080 and 1040. Nobody has tested an S8+ or a Note 8 yet.

## 8. On another Exynos

The idea carries over, the numbers don't. Find the power chip's memory, check that Linux can write it, look for the RAM's rows by their known clocks, and see which rows have empty training words. Start with an exact copy of the fastest trained row, then raise only its clock.

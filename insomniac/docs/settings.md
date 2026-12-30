# Control files of the kernel

This is the list that a control app or a shell script needs. It comes from the source of A2N R66 (commit `59a04194`), not from a phone. All files need root. "Locked" means that A2N refused the write until its app had unlocked the kernel. In this fork nothing is locked.

Frequencies are in kHz and voltages in uV, unless a row says otherwise.

## Where each setting is in ThunderTweaks and hKtweaks

Both apps come from Kernel Adiutor and only know fixed paths. This fork adds those paths next to the ones of A2N. They call the same code, so it does not matter which one you use.

| Added file | What it does |
|---|---|
| `/sys/devices/system/cpu/cpufreq/mp-cpufreq/cluster0_volt_table`, `cluster1_volt_table` | voltages of the little and the big cores. Read: one `<kHz> <uV>` per line. Write: one such line, 450000 to 1400000 uV |
| `volt_table` in `/sys/class/devfreq/17000010.devfreq_mif/` (RAM), `17000020.devfreq_int`, `17000030.devfreq_intcam`, `17000040.devfreq_disp`, `17000050.devfreq_cam` | the same for the RAM and the buses, 450000 to 950000 uV |
| `volt_table`, `max_clock`, `min_clock` in `/sys/devices/platform/13900000.mali/` | GPU voltages, 450000 to 1000000 uV, and the clock range |
| `max_freq`, `min_freq` in `/sys/class/devfreq/17000010.devfreq_mif/` | highest and lowest RAM step, 208000 to 2080000. 1794000 for the first 120 seconds after every start. A maximum of 2002000 or 2080000 also replaces 1794000 wherever the CPU, the GPU or a driver asks for it |
| `/sys/kernel/insomniac/crossbar` | clock of the path from the CPU and the GPU to the RAM: `933` = stock and for the first 120 seconds after every start, 936 to 1040 in steps of 13. Counts while the RAM is at 1794000 or above. `<MHz> <mV>` also sets the voltage, up to 950, without it 850. An undervolt of INT 667000 can't pull it below that |
| `/sys/kernel/insomniac/boot` | the overclock that comes by itself 120 seconds after the start: `1` on (default), `0` off, `<RAM MHz> <crossbar MHz>` for other clocks (RAM 1794, 2002 or 2080), with a crossbar voltage in mV behind it if you want. Written after the 120 seconds, it counts at once, and `0` goes back to stock. Reading it shows whether it was applied |
| `scaling_max_freq`, `scaling_min_freq` of each core | writable again, but only for root. Android itself still can't change them, like in A2N |

- ThunderTweaks copies the voltages it finds at its first start on a kernel and calls them "stock". Open it once before you undervolt.
- A speed that is not in the table and a voltage outside the range are refused.
- hKtweaks looks for the display and camera bus under the numbers of the S7, so there it only shows the RAM and INT.
- Settings that neither app has a page for are in [../controls](../controls): 26 buttons for "Custom Controls".

## CPU

Path prefix: `/sys/devices/system/cpu/cpufreq/policy0/` (little) and `policy4/` (big).

| File | Write | Was locked |
|---|---|---|
| `user_scaling_max_freq`, `user_scaling_min_freq` | a step of the cluster | above 1690000 little, 2314000 big |
| `ondemand/` (`sampling_rate`, `up_threshold`, `sampling_down_factor`, `ignore_nice_load`, `io_is_busy`, `boost`) | number | no |

`ondemand/down_threshold` is read only: up_threshold x 741 / 858 - 25. With `boost` on, a load over up_threshold goes straight to the highest clock. With it off, it goes up one step at a time.

| File in `/sys/kernel/hmp/` | Write | Was locked |
|---|---|---|
| `up_threshold`, `down_threshold` | 1 to 1024, default 64 and 16. A task over the first moves to the big cores, under the second back to the little ones | no |
| `sb_up_threshold`, `sb_down_threshold` | the same while semiboost is on | no |
| `boost`, `semiboost`, `boostpulse`, `boostpulse_duration`, `family_boost`, `active_down_migration`, `aggressive_up_migration` | number | no |

| File in `/sys/power/` | Write | Was locked |
|---|---|---|
| `cpu_lit_volt`, `cpu_big_volt` | `<kHz> <uV>`, 450000 to 1400000 uV | yes |
| `user_cpu0_min_freq_limit`, `user_cpu4_min_freq_limit` | 0 to the top step | no |
| `cpu_dvfs_max_temp` | °C, up to 115. Default 70 | yes |
| `cpu_dvfs_peak_temp` | read only | |
| `dvfs_dev_low_vol_trig` | battery mV, 3400 to 3600. Default 3400 | yes |
| `dvfs_dev_low_vol_peak` | read only | |
| `dvfs_sleep_time_ms` | from 1. Default 6 | no |
| `print_dvfs_table` | `1` prints every speed and voltage to the kernel log | no |
| `update_dvfs_table` | `<id> <kHz> <uV>`, see below | yes |

`update_dvfs_table` takes any clock: 0 RAM, 1 INT, 2 big, 3 little, 4 GPU, 5 INTCAM, 6 CAM, 7 DISP. **It has no voltage limit.** A typing mistake goes straight to the power chip, so an app has to check the number itself.

| File in `/sys/module/exynos_acme/parameters/` | Write | Was locked |
|---|---|---|
| `enable_suspend_freqs` | `Y` or `N` | no |
| `cpu0_suspend_min_freq`, `cpu4_suspend_min_freq`, `gpu_suspend_min_freq` | kHz | no |
| `cpu0_suspend_max_freq`, `cpu4_suspend_max_freq`, `gpu_suspend_max_freq` | up to 2002000, 2808000, 839000 | above 1690000, 2314000, 572000 |

## GPU, in `/sys/kernel/gpu/`

| File | Write | Was locked |
|---|---|---|
| `user_max_clock`, `user_min_clock` | 260000, 338000, 385000, 455000, 546000, 572000, 683000, 764000, 839000 | above 572000 |
| `gpu_volt` | `<kHz> <uV>`, 450000 to 1000000 uV | yes |
| `gpu_dvfs_max_temp` | °C, up to 110. Default 70 | yes |
| `up_threshold` | 40 to 100. Default 85 | no |
| `boost` | `1` or `0` | no |
| `gpu_asv_table`, `gpu_clock`, `gpu_busy`, `gpu_tmu`, `gpu_time_in_state`, `gpu_dvfs_peak_temp` | read only | |

## Battery and charging, in `/sys/kernel/sec_bat/`

| File | Write | Was locked |
|---|---|---|
| `charger_current` | `ac=`, `usbpd=`, `usbcd=` or `wc=` and mA, from 200 | yes |
| `batt_care` | stop level in %, 50 to 100 | yes |
| `batt_idle` | `1` or `0` | yes |
| `batt_max_temp` | °C, 30 to 50 | yes |
| `water_detection` | `1` or `0` | yes |
| `batt_temp`, `batt_volt`, `input_volt`, `fg_asoc`, `fg_fullcapnom`, `driver_variant` | read only | |

## Other

| File | Write | Was locked |
|---|---|---|
| `/sys/kernel/led_rgb/blink_delays` | `blink_on_delay=` or `blink_off_delay=` and ms, 200 to 10000 | yes |
| `/sys/kernel/led_rgb/force_curr_mode` | `normal`, `low` or `dynamic` | yes |
| `/sys/class/camera/flash/torch_max_brightness` | 1 to 17. Default 5 | yes |
| `/sys/kernel/wl_android/wifi_band` | 0 both, 1 only 2.4 GHz, 2 only 5 GHz | yes |
| `/sys/module/input_core/parameters/use_input_booster` | `Y` or `N` | no |
| `/sys/module/abox/parameters/audio_pm_qos_lit` | lowest little clock while sound plays, 455000 to 2002000 kHz | no |
| `/sys/module/abox/parameters/audio_pm_qos_big` | lowest big clock while sound plays, 741000 to 2808000 kHz | no |
| `/sys/kernel/mm/ksm/pages_to_scan_after_full_scan`, `mb_sharing` | KSM, the first is a number, the second read only | no |

## Not found in the kernel yet

The A2N app also offers a display resolution for HDMI and DeX, swap and zRam, and a calibration of the motion sensor. Those go through Android or Samsung's own files. They are listed here once they have been seen on the phone.

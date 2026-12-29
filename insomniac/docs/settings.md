# Control files of the kernel

This is the list that a control app or a shell script needs. It comes from the source of A2N R66 (commit `59a04194`), not from a phone. All files need root. "Locked" means that A2N refused the write until its app had unlocked the kernel. In this fork nothing is locked.

Frequencies are in kHz and voltages in uV, unless a row says otherwise.

## CPU

Path prefix: `/sys/devices/system/cpu/cpufreq/policy0/` (little) and `policy4/` (big).

| File | Write | Was locked |
|---|---|---|
| `user_scaling_max_freq`, `user_scaling_min_freq` | a step of the cluster | above 1690000 little, 2314000 big |
| `ondemand/` (`sampling_rate`, `up_threshold`, `sampling_down_factor`, `ignore_nice_load`, `io_is_busy`, `boost`) | number | no |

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
| `user_max_clock`, `user_min_clock` | 260000, 338000, 385000, 455000, 572000, 683000, 764000, 839000 | above 572000 |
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
| `torch_max_brightness` of the camera flash | 1 to 17. Default 5 | yes |
| `/sys/kernel/wl_android/wifi_band` | 0 both, 1 only 2.4 GHz, 2 only 5 GHz | yes |
| `use_input_booster` of the input module | `Y` or `N` | no |
| `audio_pm_qos_lit`, `audio_pm_qos_big` of the abox module | kHz | no |

## Not found in the kernel yet

The A2N app also offers a display resolution for HDMI and DeX, swap and zRam, and a calibration of the motion sensor. Those go through Android or Samsung's own files. They are listed here once they have been seen on the phone.

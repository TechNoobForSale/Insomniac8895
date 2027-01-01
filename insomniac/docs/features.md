# What this kernel does

The base is A2N R66 by ace2nutzer (commit `59a04194`), which itself is Samsung's Android 9 kernel for the S8 with 706 changes on top. This list comes from reading those changes. It has two uses: to know what the kernel offers, and to check that a new version has not lost something. The files that control each item are in [settings.md](settings.md).

## Added in this fork

| What | Since |
|---|---|
| All settings are open to root, no app has to unlock them. The switch file of the A2N app stays, so that app keeps working | 0.1 |
| USB file transfer (MTP, PTP) and WireGuard are part of the kernel. In A2N they are separate files in /system, and Android has no MTP when those files don't match the kernel | 0.1 |
| The 546 MHz GPU step is back. It was Samsung's top step. 572 MHz uses the voltage of 546 MHz, so 546 only saves power if you give it a lower voltage of its own | 0.1 |
| Voltage tables, GPU clock range and CPU limits under the paths that ThunderTweaks and hKtweaks know | 0.1 |
| 26 buttons for the settings those apps have no page for: [../controls](../controls) | 0.1 |
| RAM steps of 2002 and 2080 MHz: `max_freq` of the RAM can be changed | 1.0 |
| Crossbar up to 1040 MHz, the path from the CPU and the GPU to the RAM | 1.0 |
| RAM 2080 and crossbar 1040 come by themselves, 120 seconds after the start. A switch turns this off | 1.0 |

The phone always starts at the stock clocks. The CPU and the GPU stay there, the RAM and the crossbar only for the first two minutes, see below.

## CPU

- Clock steps up to 2808 MHz (big) and 2002 MHz (little). The boot limits are 2314 and 1690 MHz, Samsung's own.
- Voltage of every step can be changed. Highest accepted: 1.4 V, which is also the limit of the supply.
- Own ondemand governor, the only one in the kernel: fixed clock steps, a boost switch, separate values for screen on and off.
- Own limits for the time the screen is off, for CPU and GPU.
- A floor for each cluster that Android can't go below, and Samsung's own limit files are ignored.
- Own scheduler tuning (HMP) with changeable thresholds, more background work on the little cores.
- Touch boost of 1807 MHz for 200 ms, can be switched off.

## Heat and low battery

- Samsung's CPU and GPU throttling is replaced by A2N's own: one limit for the CPU up to 115 °C and one for the GPU up to 110 °C, both 70 °C by default, with a peak reading. The chip's emergency shutdown stays above them.
- Since 1.0.1 the limits win over the lowest clock, they no longer share their request with the low battery voltage, they look at how fast the heat rises, and they go down several steps at once if needed. At 120 °C (GPU 115 °C) everything goes to its lowest clock at once. The clocks come back 5 °C below the limit, in A2N 10 °C.
- When the battery voltage drops under a limit (3400 to 3600 mV) under load, the clocks step down. This prevents sudden shutdowns with an old battery.
- Samsung's over-current and battery-drop interrupts are off.

## GPU

- Steps 260, 338, 385, 455, 546, 572, 683, 764 and 839 MHz. Limit at boot: 572.
- Voltage of every step, load threshold and boost can be changed.

## RAM and buses

- The RAM starts at Samsung's maximum of 1794 MHz. 2002 and 2080 MHz can be chosen as the maximum (900 mV by default). With it, every request for 1794 MHz or more gets the maximum. The slower steps stay as they are, so the phone still saves power when it has little to do.
- The crossbar, the path from the CPU and the GPU to the RAM, starts at Samsung's 933 MHz. It can go up to 1040 MHz, separately from the RAM, and counts while the RAM is at 1794 or above. Its supply is INT's, so INT goes to 667 MHz then, with 850 mV.
- **120 seconds after the start the kernel sets RAM 2080 and crossbar 1040 by itself**, after ThunderTweaks and hKtweaks have written their settings (10 seconds after Android is up, unless you changed that). `/sys/kernel/insomniac/boot` and the button "RAM and crossbar overclock after the boot" turn it off or change the clocks. If the last run ended in a crash, a freeze or with held keys, nothing is applied until the next ordinary restart, so a phone that can't take these clocks does not end up in a loop.
- An app that writes the RAM's `max_freq` or the crossbar after those 120 seconds has the last word.
- Speed on an SM-G950F against stock, RAM 2080 and crossbar 1040 together, both measured in the same run: CPU read +3.1 %, CPU write +4.7 %, CPU copy +8.3 %, CPU delay -5.4 %, GPU read +7.1 %, GPU write +12.2 %, GPU copy +6.7 %. The CPU's gain comes mostly from the crossbar, the GPU needs both.
- Tested there for 60 seconds of CPU and GPU load, 1068 GB checked, 0 wrong. Every chip is different, and hours of use tell more than a minute.
- 2080 takes the place of Samsung's unused 2093 step. 2093 itself freezes the phone at the switch, also at 950 mV, and so does a crossbar of 1066 MHz at 850 mV.
- Why these steps are not simply switched on: Samsung left 2002 and 2093 off, so the bootloader never trains the RAM for them, and they move the crossbar to another clock source with 1066 MHz. This kernel fills in what is missing from the trained 1794 step and leaves the crossbar on its own source (`drivers/soc/samsung/insomniac_ram.h`). If the tables in the phone are not the known ones, nothing is changed and 1794 stays the maximum.
- Before a restart and in deep sleep the RAM leaves the two steps, whatever the maximum is.
- Voltages of all steps can be changed.
- INT, camera and display buses have a voltage for each step as well.
- With the screen off the buses go to their lowest useful clocks.

## Charging and battery

- Charging current for wall, USB-PD, computer port and wireless, 200 to 3000 mA. The input limits follow by themselves.
- Battery care: stops at a level from 50 to 99 %.
- Battery idle: the phone runs from the charger only.
- Heat limit while charging, 30 to 50 °C.
- Fast charging works with the screen on. Samsung's charge time limits are off.
- Full charge is 4.40 V instead of Samsung's 4.35 V, and the steps that lower it as the battery ages are gone. Battery care is the way to spare the battery.
- Water detection can be switched off.

## Screen, sound, light, input

- DeX and 2560x1440 output on every HDMI adapter, more output modes.
- Screen colour mode file can be written by apps.
- Lowest CPU clocks while sound plays can be set, against crackling.
- Notification light: blink times and brightness. Blue light while the phone runs from the charger only.
- Torch in 17 steps, stronger camera flash.
- Newer firmware for touch screen and sensors.

## Network, USB, storage

- Newer Wi-Fi driver, Wi-Fi band can be fixed to 2.4 or 5 GHz.
- WireGuard, L2TP, tethering helpers, NFS and CIFS network drives.
- USB gadget modes for network, sound, keyboard and storage. Up to 900 mA from a computer.
- exFAT and FAT through Samsung's newer sdfat driver, faster read-ahead.

## Memory

- zRam with LZ4, KSM tuning, a low memory killer that counts zRam.
- swappiness, page-cluster, dirty and free memory values can be changed by apps.

## Protection that is off

Knox, RKP, TIMA, DEFEX, dm-verity, integrity checks and audit are off, and SELinux can be permissive. The kernel reports "official" and "enforcing" to apps. `/proc/config.gz` shows Samsung's configuration, not the real one. The real one is `arch/arm64/configs/g950x_defconfig`.

## Not part of the kernel

The A2N installer also changes the ramdisk and /system: start scripts, removed Samsung apps, core sets, camera and security libraries. Those are ace2nutzer's work and not in this repository. Our zip upgrades an installed A2N R66 and leaves all of them as they are.

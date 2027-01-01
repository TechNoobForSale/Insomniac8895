# Insomniac8895

Insomniac kernel for the Samsung Galaxy S8 with the Exynos 8895, on Android 9.

Everything A2N can do, plus a faster way to the RAM: **RAM at 2080 MHz** instead of 1794 and **the crossbar at 1040 MHz** instead of 933, set by the kernel itself two minutes after the start.

## Install

1. The phone has to be a Galaxy S8 with the Exynos chip (SM-G950F or SM-G950FD) on Android 9, with **A2N R66 already installed** and started once. The zip replaces the kernel and its device tree and keeps everything else, Magisk included. It checks all this and changes nothing if something doesn't fit.
2. Make a backup of Boot in TWRP. That is also the way back.
3. Flash `Insomniac-S8-1.0.1-G950F.zip` in TWRP and restart.
4. Two minutes after the start, `cat /sys/kernel/insomniac/boot` as root should end with `applied`.

If the phone freezes or restarts after those two minutes, your chip can't take these clocks. The kernel notices the crash and stays at stock until the next ordinary restart. `echo "2002 1001" > /sys/kernel/insomniac/boot` tries lower ones, `echo 0 > /sys/kernel/insomniac/boot` turns it off. Both are forgotten at a restart, so put them into an app or a script that runs at boot.

**You do this at your own risk.** Every chip is different. An overclock that is too high for yours can damage the data on the phone, so keep a backup.

## Buttons in ThunderTweaks, all at once

ThunderTweaks and hKtweaks have pages for the clocks and voltages. For everything else this kernel offers, one script fills their **Custom Controls** page with 26 ready-made buttons: the overclock after the boot, the crossbar, heat limits, charging currents, battery care, apps on all cores, touch boost, torch, notification light, Wi-Fi band and more ([full list](insomniac/controls)).

You need root, and this file: **[s8_controls.sh](insomniac/controls/buttons/s8_controls.sh)** (also in the release).

1. Install ThunderTweaks or hKtweaks, open it once, give it root and close it.
2. Copy `s8_controls.sh` to the phone and run it as root. From a PC:

   ```
   adb push s8_controls.sh /data/local/tmp/
   ```
   ```
   adb shell su -c "sh /data/local/tmp/s8_controls.sh"
   ```

   Without a PC, put the file into Download and type this in Termux or any other terminal app:

   ```
   su -c "sh /sdcard/Download/s8_controls.sh"
   ```
3. It answers "26 of the kernel's buttons are in the list now". Open the app and go to **Custom Controls**.
4. Nothing changes until you move a button. To keep a value after a restart, tick **On boot** in the menu of that button.

Buttons you made yourself stay, and so does "On boot" on the ones you already use. After a kernel update, run the new file again: it only adds what is missing. The old list is kept next to the new one as `controls.json.old`.

## Where it comes from

It is a fork of [ace2nutzer's A2N kernel](https://github.com/ace2nutzer/Samsung_dreamlte_Kernel), release R66, with its whole history. Almost everything good in here is ace2nutzer's work. Please support the original.

## What is different from A2N

| Change | Since |
|---|---|
| All settings are open to root, without an app that has to unlock them (`security/a2n.c`) | 0.1 |
| USB file transfer (MTP) works again | 0.1 |
| Samsung's 546 MHz GPU step is back | 0.1 |
| Everything can be set from ThunderTweaks or hKtweaks | 0.1 |
| RAM at 2002 and 2080 MHz | 1.0 |
| Crossbar (the path from the CPU and the GPU to the RAM) up to 1040 MHz | 1.0 |
| Both set by the kernel 120 seconds after the start, but not after a crash, with a switch to turn it off | 1.0 |
| The heat limits of the CPU and the GPU hold at every setting. In A2N they can't go below the lowest clock, so with the lowest clock locked to the highest they do nothing | 1.0.1 |

Every A2N feature stays. [How the overclock works](insomniac/docs/overclock.md), [all features](insomniac/docs/features.md), [every control file](insomniac/docs/settings.md), [buttons for ThunderTweaks and hKtweaks](insomniac/controls).

## Speed

SM-G950F against stock, both measured in the same run with `insomniac/tools/ram/s8ram.c`, CPU and GPU clocks held equal:

| GB/s | Stock 1794 / 933 | RAM 2080 / crossbar 1040 | |
|---|---|---|---|
| CPU read, 8 cores | 10.31 | 10.82 | +3.1 % |
| CPU write, 8 cores | 11.10 | 11.61 | +4.7 % |
| CPU copy, 8 cores | 7.80 | 8.46 | +8.3 % |
| CPU delay (ns) | 169.66 | 160.65 | -5.4 % |
| GPU read | 19.53 | 20.96 | +7.1 % |
| GPU write | 20.95 | 23.53 | +12.2 % |
| GPU copy | 6.50 | 6.95 | +6.7 % |

The percentages are the median of the rounds, so they can differ a little from the two columns. The same settings passed 60 seconds of full CPU and GPU load with 1068 GB checked and 0 wrong.

**How it is done, and how to do it again on your own kernel or phone: [RAM and crossbar overclock, step by step](insomniac/docs/overclock.md).**

## Heat

The CPU and the GPU each have a limit, 70 °C after the start, up to 115 and 110 °C. Above it the clocks step down, as far as it takes, and come back 5 °C below it. [s8_heat.sh](insomniac/tools/heat/s8_heat.sh) checks it on the phone: it loads all cores for 30 seconds, shows heat and clocks every second and puts everything back.

## Building

`HOW-TO-BUILD` is the original guide. GCC 7.5.0 for aarch64 is used here as well. With a newer host compiler, add `HOSTCFLAGS="-O2 -fomit-frame-pointer -fcommon -w"` to `make`.

The build needs the `lz4` program. Without it, the build does not complain, but the kernel restarts at the splash screen ("compression method gzip not configured"). `insomniac/zip/make_zip.sh` checks this. `insomniac/tools/qemu_boot.py` starts a build in QEMU before it goes on a phone.

## Licence

The kernel is under the GPL version 2, see `COPYING`. The A2N Kernel Control app and the A2N installer package are not part of this repository. They belong to ace2nutzer.

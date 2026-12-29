# Insomniac8895

Insomniac kernel for the Samsung Galaxy S8 with the Exynos 8895, on Android 9.

**Work in progress.** 0.1.1 runs on a phone (SM-G950F, Alexis ROM 9.3). 0.2 with the faster RAM is being tested.

It is a fork of [ace2nutzer's A2N kernel](https://github.com/ace2nutzer/Samsung_dreamlte_Kernel), release R66, with its whole history. Almost everything good in here is ace2nutzer's work. Please support the original.

## What is different from A2N

| Change | State |
|---|---|
| All settings are open to root, without an app that has to unlock them (`security/a2n.c`) | works, 0.1.1 |
| USB file transfer (MTP) works again | works, 0.1.1 |
| Samsung's 546 MHz GPU step is back | works, 0.1.1 |
| Everything can be set from ThunderTweaks or hKtweaks | works, 0.1.1 |
| RAM above 1794 MHz, selectable, never by itself | being worked on. **In 0.2 the steps 2002 and 2093 freeze the phone, don't select them** |
| Faster crossbar (the path from the CPU and the GPU to the RAM) | 932 to 1066 MHz comes with the faster RAM, more is planned |

Every A2N feature stays.

## Building

`HOW-TO-BUILD` is the original guide. GCC 7.5.0 for aarch64 is used here as well. With a newer host compiler, add `HOSTCFLAGS="-O2 -fomit-frame-pointer -fcommon -w"` to `make`.

The build needs the `lz4` program. Without it, the build does not complain, but the kernel restarts at the splash screen ("compression method gzip not configured"). `insomniac/zip/make_zip.sh` checks this. `insomniac/tools/qemu_boot.py` starts a build in QEMU before it goes on a phone.

## Licence

The kernel is under the GPL version 2, see `COPYING`. The A2N Kernel Control app and the A2N installer package are not part of this repository. They belong to ace2nutzer.

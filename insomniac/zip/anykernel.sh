### AnyKernel3 Ramdisk Mod Script
## osm0sis @ xda-developers
## Insomniac kernel for the Galaxy S8 (SM-G950F), an upgrade of an installed A2N R66.
## It replaces the kernel and its device tree. The ramdisk, with Magisk and the
## A2N start scripts in it, /system and /data are not touched.

### AnyKernel setup
# global properties
properties() { '
kernel.string=Insomniac kernel @VERSION@ for the Galaxy S8 (SM-G950F), based on A2N R66 by ace2nutzer
do.devicecheck=0
do.modules=0
do.systemless=0
do.cleanup=1
do.cleanuponabort=1
supported.versions=
supported.patchlevels=
supported.vendorpatchlevels=
'; } # end properties


### AnyKernel install
# boot shell variables
BLOCK=/dev/block/platform/11120000.ufs/by-name/BOOT;
IS_SLOT_DEVICE=0;
RAMDISK_COMPRESSION=auto;
PATCH_VBMETA_FLAG=auto;

# import functions/variables and setup patching - see for reference (DO NOT REMOVE)
. tools/ak3-core.sh;

# phone check: the bootloader knows the real model, the ROM may say something else
model=$(getprop ro.boot.em.model 2>/dev/null);
[ "$model" ] || model=$(grep -o 'androidboot.em.model=[^ ]*' /proc/cmdline 2>/dev/null | cut -d= -f2);
loader=$(getprop ro.boot.bootloader 2>/dev/null);
[ "$loader" ] || loader=$(getprop ro.bootloader 2>/dev/null);
case "$model" in
  SM-G950F|SM-G950FD) ui_print "Phone: $model";;
  *)
    case "$loader" in
      G950F*) ui_print "Phone: SM-G950F (bootloader $loader)";;
      *) abort "This kernel is only for the SM-G950F and SM-G950FD. This phone says \"$model\" \"$loader\". Nothing was changed.";;
    esac;
  ;;
esac;

# boot install
split_boot; # the ramdisk is not unpacked, so it stays as it is

cd $SPLITIMG;
[ -f ramdisk.cpio ] || abort "This boot image has no ramdisk. Nothing was changed.";
[ -f extra ] || abort "This boot image has no device tree, so it is not from an S8 on Android 9. Nothing was changed.";
magiskboot cpio ramdisk.cpio "exists init.a2n.rc" || abort "A2N R66 is not installed. Flash it first, start the phone once, then flash this zip. Nothing was changed.";

magiskboot cpio ramdisk.cpio test;
case $? in
  0) ui_print "Root: none found, the phone stays unrooted";;
  1) ui_print "Root: Magisk found, it stays";;
  *) ui_print "Root: the ramdisk was changed by another root tool. It stays as it is, but this was not tested";;
esac;
cd $AKHOME;

flash_boot; # writes the new kernel and device tree with the old ramdisk
## end boot install

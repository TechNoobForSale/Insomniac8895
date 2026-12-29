#!/system/bin/sh
# Read-only report for the Galaxy S8 (Exynos 8895) with the A2N kernel.
# Changes no setting. The only file it writes to is print_dvfs_table, which
# makes the kernel print its speed and voltage table into the boot log.
# Every read has a 3 second limit. Run as root.
[ "$(id -u)" = 0 ] || { echo "Needs root. Use: su -c 'sh $0'"; exit 1; }
R=${R:-}                      # test prefix, empty on the phone
D=${D:-/data/local/tmp}
W=$D/s8dump
rm -rf "$W" "$D/s8dump.tgz"; mkdir -p "$W" || exit 1
TMP=$W/.one

# hide serial numbers and network addresses
clean() { sed -E -e 's/(serial(no)?|imei|ap_serial|em\.did|cpuid|unique[a-z_]*)([=: ]+)[0-9A-Za-z]+/\1\3HIDDEN/g' \
              -e 's/([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}/HIDDEN_MAC/g'; }

rd() {
  : > "$TMP"
  cat "$1" > "$TMP" 2>/dev/null < /dev/null &
  pid=$!; n=0
  while kill -0 $pid 2>/dev/null; do
    n=$((n + 1))
    [ $n -gt 30 ] && { kill -9 $pid 2>/dev/null; echo "STUCK"; return; }
    sleep 0.1
  done
  head -c 6000 "$TMP"; echo
}
show() { for f in "$@"; do [ -f "$f" ] && [ -r "$f" ] && { echo "[$f]"; rd "$f"; }; done; }
tree() { for d in "$@"; do [ -d "$d" ] && for f in "$d"/*; do show "$f"; done; done; }

echo "1/6 system"
{
  uname -a; cat $R/proc/version
  for p in ro.product.model ro.product.device ro.bootloader ro.build.display.id ro.build.version.release ro.boot.hardware.revision; do echo "$p=$(getprop $p)"; done
  echo "cmdline: $(cat $R/proc/cmdline)"
  echo "selinux: $(getenforce 2>/dev/null)"
  show $R/proc/meminfo $R/proc/iomem $R/proc/modules $R/proc/partitions $R/sys/class/sec/sec_hw_param/ddr_info
  ls -l $R/dev/block/platform/11120000.ufs/by-name/
  for m in $R/system/lib/modules/*.ko $R/vendor/lib/modules/*.ko; do [ -f "$m" ] && echo "$m: $(modinfo "$m" 2>/dev/null | grep vermagic)"; done
} 2>&1 | clean > "$W/system.txt"
cp $R/proc/config.gz "$W/config.gz" 2>/dev/null

echo "2/6 kernel settings"
{
  show $R/sys/module/a2n/parameters/a2n_allow
  tree $R/sys/devices/system/cpu/cpufreq $R/sys/devices/system/cpu/cpufreq/policy0 $R/sys/devices/system/cpu/cpufreq/policy4
  for d in $R/sys/devices/system/cpu/cpufreq/*/; do case $d in */policy?/) for g in ${d}*/; do tree ${g%/}; done;; *) tree ${d%/};; esac; done
  tree $R/sys/kernel/gpu $R/sys/kernel/sec_bat $R/sys/kernel/led_rgb $R/sys/kernel/wl_android $R/sys/kernel/hmp
  for f in $R/sys/power/*; do case $f in *wakeup_count|*wait_for*|*/state|*autosleep) ;; *) show $f;; esac; done
  for d in $R/sys/module/*/parameters; do
    case $d in *exynos*|*cpufreq*|*a2n*|*sec_*|*decon*|*mali*|*zram*|*lowmem*|*wakeup*|*boost*) tree $d;; esac
  done
} 2>&1 | clean > "$W/settings.txt"

echo "3/6 RAM and buses"
for d in $R/sys/class/devfreq/*; do tree "$d" "$d/interactive" "$d/trans_stat"; done 2>&1 > "$W/devfreq.txt"

echo "4/6 supplies and heat"
{
  for d in $R/sys/class/regulator/*; do [ -f $d/name ] && echo "$(cat $d/name) $(cat $d/microvolts 2>/dev/null) $(cat $d/state 2>/dev/null)"; done
  for z in $R/sys/class/thermal/thermal_zone*; do show $z/type $z/temp $z/policy; for t in $z/trip_point_*_temp; do show $t; done; done
} 2>&1 > "$W/supplies.txt"

echo "5/6 debug folders"
{
  ls -R $R/sys/kernel/debug 2>/dev/null | head -3000
  show $R/sys/kernel/debug/regulator/regulator_summary $R/sys/kernel/debug/clk/clk_summary
  for d in ect vclk acpm_framework; do ls -l $R/sys/kernel/debug/$d 2>/dev/null; done
} 2>&1 | clean > "$W/debug.txt"

echo "6/6 speed and voltage table, boot log"
[ -w $R/sys/power/print_dvfs_table ] && echo 1 > $R/sys/power/print_dvfs_table
sleep 1
dmesg 2>/dev/null | clean > "$W/dmesg.txt"
[ -r $R/proc/last_kmsg ] && cat $R/proc/last_kmsg 2>/dev/null | clean > "$W/last_kmsg.txt"
rm -f "$TMP"
cd "$D" && tar -czf s8dump.tgz s8dump && chmod 644 s8dump.tgz && rm -rf "$W"
echo "DONE: $D/s8dump.tgz, $(wc -c < $D/s8dump.tgz) bytes"

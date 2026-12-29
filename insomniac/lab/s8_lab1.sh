#!/system/bin/sh
# Galaxy S8 lab 1: copies the tables of the power chip and of the RAM, and
# notes which clocks the phone uses at each RAM speed. Run as root, takes
# about 15 seconds. The module only reads. To get each RAM speed, the script
# raises the lowest clock of the big cores for a second (at most to 2314 MHz,
# the normal limit) and puts it back at the end.
[ "$(id -u)" = 0 ] || { echo "Needs root. Use: su -c \"sh $0\""; exit 1; }
R=${R:-}                      # test prefix, empty on the phone
D=${D:-/data/local/tmp}
W=$D/s8lab1
P=$R/proc/insomniac_s8
F=$R/sys/power/user_cpu4_min_freq_limit
M=$(ls -d $R/sys/class/devfreq/*devfreq_mif | head -n 1)
I=$(ls -d $R/sys/class/devfreq/*devfreq_int | head -n 1)
rm -rf "$W" "$D/s8lab1.tgz"; mkdir -p "$W" || exit 1

[ -d $P ] || insmod $D/insomniac_s8.ko || { echo "The module does not load. It needs the Insomniac kernel 0.1.1, this is $(uname -r)"; exit 1; }
uname -a > $W/uname.txt
# each step is written to the storage at once, so nothing is lost in a crash
[ -f $P/ect ] && cat $P/ect > $W/ect.bin; sync
echo "1/3 clock and RAM table: $(wc -c < $W/ect.bin) bytes"
dd if=$P/acpm of=$W/acpm.bin bs=4096 2>/dev/null; sync
echo "2/3 power chip: $(wc -c < $W/acpm.bin) bytes"
echo "3/3 clocks at each RAM speed"

old=$(cat $F); old=${old%% *}
trap 'echo $old > $F' EXIT
for v in 0 858000 962000 1170000 1469000 1703000 2002000 2314000; do
  echo $v > $F; sleep 1
  {
    echo "floor $v ram $(cat $M/cur_freq) int $(cat $I/cur_freq) big $(cat $R/sys/devices/system/cpu/cpufreq/policy4/scaling_cur_freq)"
    cat $P/clocks
    echo "after ram $(cat $M/cur_freq)"
  } > $W/clocks_$v.txt
  sync; head -n 1 $W/clocks_$v.txt
done
echo $old > $F; trap - EXIT
dd if=$P/acpm of=$W/acpm_after.bin bs=4096 2>/dev/null
echo 1 > $R/sys/power/print_dvfs_table; dmesg | tail -n 400 > $W/dmesg.txt
rmmod insomniac_s8
cd $D && tar -czf s8lab1.tgz s8lab1 && chmod 644 s8lab1.tgz && rm -rf "$W"
echo "DONE: $D/s8lab1.tgz, $(wc -c < $D/s8lab1.tgz) bytes"

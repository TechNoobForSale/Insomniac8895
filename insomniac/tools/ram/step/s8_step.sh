#!/system/bin/sh
# Galaxy S8, Insomniac kernel 0.2: takes the trained 1794 step of the RAM and raises
# only its clock, 26 MHz at a time, up to 2002. Needs root, s8ram and s8step.ko in the
# same folder.	sh s8_step.sh		(sh s8_step.sh new = forget earlier results)
# Every step is written to s8step.txt before it is tried. After a freeze or a restart
# just start it again: it notes the step that failed and goes on without it. Nothing
# stays, every restart brings the stock tables back.
R=$S8_ROOT
D=$(cd "$(dirname "$0")" && pwd)
M=$R/sys/class/devfreq/17000010.devfreq_mif
P=$R/sys/module/s8step/parameters
LOG=$D/s8step.txt
SEC=${SEC:-4}
LONG=${LONG:-60}

[ "$(id -u)" = 0 ] || { echo "This needs root: su -c \"sh $0\""; exit 1; }
[ "$1" = new ] && rm -f $LOG
touch $LOG
[ -d $P ] || insmod $D/s8step.ko || { echo "s8step.ko does not load. It needs the Insomniac kernel 0.2, this is $(uname -r)."; exit 1; }
chmod 755 $D/s8ram
say() { echo "$@"; echo "$@" >> $LOG; sync; }
finish() {
	trap - EXIT
	echo 1794000 > $M/max_freq
	echo s8step > $R/sys/power/wake_unlock
	sleep 0.3
	rmmod s8step
	echo "RAM is back at 1794 MHz. The voltages go back with the next restart."
	exit ${1:-1}
}
trap finish INT TERM HUP EXIT
echo s8step > $R/sys/power/wake_lock
echo 1794000 > $M/max_freq
# enough voltage for all steps, so that it can't be the reason. The lowest one that holds comes later.
echo "0 2002000 900000" > $R/sys/power/update_dvfs_table
echo "1 667000 850000" > $R/sys/power/update_dvfs_table

ok() { grep -q "^OK $1$" $LOG; }
failed() { ! ok $1 && grep -q "^TRY $1:" $LOG; }
# try <key> <seconds> "<slot>" <text>: 0 = passed now or earlier, 1 = failed earlier
try() {
	ok $1 && return 0
	if failed $1; then
		say "  FAILED: $1 (freeze, restart or wrong data)"
		return 1
	fi
	sleep 0.3
	echo "$3" > $P/slot || { say "  s8step refused $3"; finish; }
	say "TRY $1: $4"
	(sleep 2; cat $P/now > $D/now.out) &
	$D/s8ram check 2002 $2 > $D/s8ram.out; rc=$?
	wait
	now=$(cat $D/now.out)
	# The kernel names the step after the clock registers, so it calls the copy "1794".
	# The power chip itself knows which slot is in use.
	case "$now" in "step 2002 RAM ${3%% *} "*) real=1;; *) real=0;; esac
	while IFS= read -r l; do
		case "$l" in *"did not stay"*) ;; *) say "$l";; esac
	done < $D/s8ram.out
	say "  power chip: $now"
	rm -f $D/s8ram.out $D/now.out
	[ $rc = 3 ] && rc=0
	if [ $rc = 0 ] && [ $real = 0 ]; then
		say "The RAM never got to the slot, so this says nothing. No restart needed."
		finish 3
	fi
	if [ $rc != 0 ]; then
		say "Stopped at $1 ($rc). Restart the phone now, then start this script once more."
		finish $rc
	fi
	say "OK $1"
	return 0
}

say ""
say "=== $(date), $(uname -r), battery $(cat $R/sys/class/power_supply/battery/capacity) %"
try copy $SEC "1794 1794 933 0" "the 2002 slot as an exact copy of 1794" || { say "Even the exact copy fails, so it is the slot itself. That's all for this script."; finish 0; }
T=2002
try timing $SEC "1794 2002 933 0" "1794 MHz with the longer timings of 2002" || T=1794
best=1794
for c in 1820 1846 1872 1898 1924 1950 1976 2002; do
	try $c-t$T $SEC "$c $T 933 0" "$c MHz, timings $T" || break
	best=$c
done
say "Highest clock so far: $best MHz, timings $T"
bar=933
[ $best != 1794 ] && try $best-bar $SEC "$best $T 1066 0" "$best MHz with the crossbar at 1066" && bar=1066
if try $best-$bar-long $LONG "$best $T $bar 0" "$best MHz, crossbar $bar, $LONG seconds" && ! grep -q "^OK speed-$best-$bar$" $LOG; then
	sleep 0.3
	echo "$best $T $bar 0" > $P/slot
	say "Speed, the steps take turns. \"2002\" is the slot, here $best MHz with the crossbar at $bar."
	$D/s8ram compare 4 1794 2002 > $D/s8ram.out; rc=$?
	while IFS= read -r l; do say "$l"; done < $D/s8ram.out
	rm -f $D/s8ram.out
	[ $rc = 0 ] && say "OK speed-$best-$bar"
fi
say "Done."
finish 0

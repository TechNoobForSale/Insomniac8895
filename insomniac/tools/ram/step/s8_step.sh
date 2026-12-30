#!/system/bin/sh
# Galaxy S8, Insomniac kernel 0.2: raises the RAM's clock (up to 2093) and the crossbar's
# clock (933 to 1170) apart from each other, starting from the trained 1794 step. Then
# each of them alone and both together for a minute, and their speed against stock.
# Needs root, s8ram and s8step.ko in the same folder.
#	sh s8_step.sh		start, or go on after a freeze
#	sh s8_step.sh 2093	only the RAM at 2093: what stops it, and what helps
#	sh s8_step.sh final	RAM 2080 and crossbar 1040 together, for a minute
#	sh s8_step.sh stop	stop it, also when the connection was cut
#	sh s8_step.sh new	forget earlier results
# Every step is written to s8step.txt before it is tried. If the phone restarted in the
# middle of a step, the next start notes it as failed and goes on without it. Nothing
# stays, every restart brings the stock tables back.
R=$S8_ROOT
D=$(cd "$(dirname "$0")" && pwd)
M=$R/sys/class/devfreq/17000010.devfreq_mif
P=$R/sys/module/s8step/parameters
LOG=$D/s8step.txt
SEC=${SEC:-4}
LONG=${LONG:-60}
RAM_MV=${RAM_MV:-900}
BAR_MV=${BAR_MV:-850}
BAR2_MV=${BAR2_MV:-900}
HEAT=${HEAT:-100}
CPUT=$R/sys/power/cpu_dvfs_max_temp
GPUT=$R/sys/kernel/gpu/gpu_dvfs_max_temp
BOOT=$(cat $R/proc/sys/kernel/random/boot_id)

[ "$(id -u)" = 0 ] || { echo "This needs root: su -c \"sh $0\""; exit 1; }
other=$(cat $D/s8step.pid 2>/dev/null)
if [ -n "$other" ] && grep -q s8_step $R/proc/$other/cmdline 2>/dev/null; then
	[ "$1" = stop ] && { kill $other; echo "Stopping it, this can take a minute."; exit 0; }
	echo "It is still running in the background. This shows how far it is:  tail $LOG"
	exit 1
fi
[ "$1" = stop ] && { echo "It is not running."; exit 0; }
[ "$1" = new ] && rm -f $LOG $D/s8look.txt
touch $LOG
echo $$ > $D/s8step.pid
# the file first: it counts, also when nobody is connected any more
say() { echo "$@" >> $LOG; sync; echo "$@" 2>/dev/null; }
trap '' PIPE HUP
echo 1794000 > $M/max_freq
sleep 0.3
[ -d $P ] && rmmod s8step
insmod $D/s8step.ko || { echo "s8step.ko does not load. It needs the Insomniac kernel 0.2, this is $(uname -r)."; rm -f $D/s8step.pid; exit 1; }
chmod 755 $D/s8ram
finish() {
	trap '' EXIT INT TERM
	[ -n "$busy" ] && kill $busy 2>/dev/null
	echo 1794000 > $M/max_freq
	[ -n "$heat_c" ] && echo $heat_c > $CPUT
	[ -n "$heat_g" ] && echo $heat_g > $GPUT
	echo s8step > $R/sys/power/wake_unlock
	sleep 0.3
	rmmod s8step
	rm -f $D/s8step.pid $D/now.out $D/s8ram.out $D/look.out
	echo "RAM, crossbar and heat limits are back at what they were. The voltages go back with the next restart." 2>/dev/null
	exit ${1:-1}
}
limit() { sed -n 's/^\[max_temp_user][^0-9]*\([0-9]*\).*/\1/p' $1; }
heat_c=$(limit $CPUT)
heat_g=$(limit $GPUT)
trap finish INT TERM EXIT
echo s8step > $R/sys/power/wake_lock
# the 70 degrees after a restart slow the big cores down after half a minute, that spoils the speeds
echo $HEAT > $CPUT
echo $HEAT > $GPUT
# enough voltage for all steps, so that it can't be the reason. The lowest one that holds comes later.
volts() {
	echo "0 2002000 ${1}000" > $R/sys/power/update_dvfs_table
	echo "1 667000 ${2}000" > $R/sys/power/update_dvfs_table
}
volts $RAM_MV $BAR_MV
for r in $R/sys/class/regulator/*; do
	case "$(cat $r/name 2>/dev/null)" in vdd_mif) VR=$r/microvolts;; vdd_int) VB=$r/microvolts;; esac
done

ok() { grep -q "^OK $1$" $LOG; }
# failed: wrong data, or the phone has restarted since the step began. Only the connection cut: it is tried again.
failed() {
	ok $1 && return 1
	grep -q "^BAD $1$" $LOG && return 0
	grep -q "^TRY $1:" $LOG && [ "$(grep "^BOOT $1 " $LOG | tail -n 1)" != "BOOT $1 $BOOT" ]
}
now() {
	n=$(cat $P/now)
	[ -n "$VR" ] && [ -n "$VB" ] && n="$n, $(($(cat $VR) / 1000)) mV RAM, $(($(cat $VB) / 1000)) mV crossbar"
	echo "$n" > $D/now.out
}
# try <key> <seconds> "<slot>" <text>: 0 = passed now or earlier, 1 = failed earlier
try() {
	ok $1 && return 0
	if failed $1; then
		say "  FAILED: $1 (freeze, restart or wrong data)"
		return 1
	fi
	sleep 0.3
	echo "$3" > $P/slot || { say "  s8step refused $3"; finish; }
	echo "BOOT $1 $BOOT" >> $LOG
	say "TRY $1: $4"
	( sleep 2; now; s=2
	  if [ -n "$LOOK" ]; then
		for i in 1 2 3; do echo "### $1, look $i"; cat $R/proc/s8look; done >> $LOOK
		sync
	  fi
	  while [ $((s + 10)) -lt $2 ]; do sleep 10; s=$((s + 10)); say "  $s seconds"; done ) &
	busy=$!
	$D/s8ram check 2002 $2 > $D/s8ram.out 2>/dev/null; rc=$?
	wait $busy
	busy=
	now=$(cat $D/now.out)
	set -- "$1" "$2" $3
	# The kernel names the step after the clock registers, so it calls the copy "1794".
	# The power chip itself knows which slot is in use.
	b=$5; [ $b = 933 ] && b=932
	case "$now" in "step 2002 RAM $3 crossbar $b"*) real=1;; *) real=0;; esac
	while IFS= read -r l; do
		case "$l" in *"did not stay"*) ;; *) say "$l";; esac
	done < $D/s8ram.out
	say "  power chip: $now"
	[ $rc = 3 ] && rc=0
	if [ $rc = 0 ] && [ $real = 0 ]; then
		say "The clocks never got there, so this says nothing. No restart needed."
		finish 3
	fi
	if [ $rc != 0 ] && [ $rc != 2 ]; then
		say "s8ram ended early ($rc), so this says nothing. No restart needed."
		finish 3
	fi
	if [ $rc != 0 ]; then
		say "BAD $1"
		say "Stopped at $1 ($rc). Restart the phone now, then start this script once more."
		finish $rc
	fi
	say "OK $1"
	return 0
}
# speed <key> "<slot>" <text>
speed() {
	ok $1 && return
	if failed $1; then
		say "  FAILED: $1 (freeze or restart)"
		return
	fi
	sleep 0.3
	echo "$2" > $P/slot || finish
	echo "BOOT $1 $BOOT" >> $LOG
	say "TRY $1: speed against stock, the steps take turns. \"2002\" stands for $3."
	# its dots go to nowhere: when the connection is cut, they would end it
	$D/s8ram compare 4 1794 2002 > $D/s8ram.out 2>/dev/null; rc=$?
	while IFS= read -r l; do say "$l"; done < $D/s8ram.out
	if [ $rc = 0 ]; then say "OK $1"; else say "BAD $1"; say "  no result ($rc)"; fi
}

say ""
say "=== $(date), $(uname -r), battery $(cat $R/sys/class/power_supply/battery/capacity) %, running for $(cut -d. -f1 $R/proc/uptime) seconds"

# 2093 froze at 900 and at 950 mV, 2080 passed without one wrong bit, and the clock
# generator is far from its end (rated to 4500 MHz, runs at 4186 for 2093 and at 4368
# for Samsung's own 546). From 1352 up the controller makes the PHY look for the read
# data again at every switch and then every 10 ms, and the phone was gone within that
# time. So: 2093 with that search only at the switch, then without it. Each first at
# 2002, to see if the RAM runs without it at all. Before that a look at the PHY's
# registers at four clocks, that shows what drifts towards an edge.
if [ "$1" = 2093 ]; then
	SHOW=$D/s8look.txt
	# once <key> <text>: 0 = go ahead with it now, 1 = done, 2 = the phone restarted in it
	once() {
		ok $1 && return 1
		if failed $1; then say "  FAILED: $1 (freeze or restart)"; return 2; fi
		echo "BOOT $1 $BOOT" >> $LOG
		say "TRY $1: $2"
	}
	reads() {	# <key> <text> <whole>
		once $1 "$2"
		case $? in 1) return 0;; 2) return 1;; esac
		echo $3 > $P/whole
		if cat $R/proc/s8look > $D/look.out; then say "OK $1"; else say "BAD $1"; return 1; fi
	}
	mode=
	reads read-1 "reading the RAM's PHY, the registers that the power chip uses" 0 && mode=0
	[ -n "$mode" ] && reads read-2 "reading all of its registers" 1 && mode=1
	if [ -n "$mode" ]; then
		echo $mode > $P/whole
		LOOK=$SHOW
		for c in 1794 1898 2002 2080; do
			t=2093; [ $c = 1794 ] && t=1794
			try look-$c $SEC "$c $t 933 0" "$c MHz, a look at the PHY" || break
		done
		LOOK=
	fi
	won=
	for n in 1 0; do
		[ $n = 1 ] && text="search for the read data only at the switch" || text="without the search for the read data"
		sleep 0.3
		volts $RAM_MV $BAR_MV
		try 2002-search$n $SEC "2002 2093 933 0 $n" "2002 MHz, $text" || continue
		sleep 0.3
		volts 950 $BAR_MV
		LOOK=${mode:+$SHOW}
		try 2093-search$n $SEC "2093 2093 933 0 $n" "2093 MHz at 950 mV, $text"; rc=$?
		LOOK=
		[ $rc = 0 ] || continue
		try 2093-search$n-long $LONG "2093 2093 933 0 $n" "2093 MHz at 950 mV, $LONG seconds" && won=$n && break
	done
	if [ -n "$won" ]; then
		say "2093 HOLDS at 950 mV with search $won."
		speed 2093-search$won-bandwidth "2093 2093 933 0 $won" "RAM 2093, crossbar 933"
		try 2093-search$won-1040-long $LONG "2093 2093 1040 0 $won" "2093 MHz with the crossbar at 1040, $LONG seconds" &&
			speed 2093-search$won-1040-bandwidth "2093 2093 1040 0 $won" "RAM 2093, crossbar 1040"
	fi
	say "Done. Please send s8step.txt and s8look.txt."
	finish 0
fi

# what kernel 1.0 offers as the highest: both at their top together
if [ "$1" = final ]; then
	top=
	try 2080-1040 $SEC "2080 2093 1040 0" "RAM 2080, crossbar 1040" &&
		try 2080-1040-long $LONG "2080 2093 1040 0" "RAM 2080, crossbar 1040, $LONG seconds" && top=1
	if [ -n "$top" ]; then
		speed bandwidth-2080-1040 "2080 2093 1040 0" "RAM 2080, crossbar 1040"
		say "2080 with 1040 HOLDS for $LONG seconds at $RAM_MV and $BAR_MV mV."
	else
		say "2080 with 1040 does not hold. 2002 with 1040 did."
	fi
	say "Done."
	finish 0
fi

try copy $SEC "1794 1794 933 0" "the 2002 slot as an exact copy of 1794" || { say "Even the exact copy fails, so it is the slot itself. That's all for this script."; finish 0; }

# the crossbar alone, RAM at its stock 1794
bar=933
for b in 936 962 988 1014 1040 1066 1092 1118 1144 1170; do
	try bar-$b $SEC "1794 1794 $b 0" "crossbar $b, RAM 1794" || break
	bar=$b
done
say "Highest crossbar so far: $bar MHz"
while [ $bar -gt 936 ]; do
	try bar-$bar-long $LONG "1794 1794 $bar 0" "crossbar $bar, RAM 1794, $LONG seconds" && break
	bar=$((bar - 26))
done
[ $bar -gt 936 ] && speed bandwidth-bar-$bar "1794 1794 $bar 0" "RAM 1794, crossbar $bar"

# the RAM alone, crossbar at its stock 933
T=2002
try timing $SEC "1794 2002 933 0" "1794 MHz with the longer timings of 2002" || T=1794
ram=1794
for c in 1820 1846 1872 1898 1924 1950 1976 2002; do
	try $c-t$T $SEC "$c $T 933 0" "$c MHz, timings $T" || break
	ram=$c
done
say "Highest RAM so far: $ram MHz, timings $T"
while [ $ram -gt 1794 ]; do
	try $ram-933-long $LONG "$ram $T 933 0" "RAM $ram, crossbar 933, $LONG seconds" && break
	ram=$((ram - 26))
done
[ $ram -gt 1794 ] && speed bandwidth-$ram-933 "$ram $T 933 0" "RAM $ram, crossbar 933"

# both
if [ $ram -gt 1794 ] && [ $bar -gt 936 ]; then
	try $ram-$bar-long $LONG "$ram $T $bar 0" "RAM $ram, crossbar $bar, $LONG seconds" &&
		speed bandwidth-$ram-$bar "$ram $T $bar 0" "RAM $ram, crossbar $bar"
fi

# the RAM above 2002, timings of 2093, crossbar at its stock 933
top=$ram
if [ $ram = 2002 ]; then
	passed=
	for c in 2002 2028 2054 2080 2093; do
		try $c-t2093 $SEC "$c 2093 933 0" "$c MHz, timings 2093" || break
		passed="$c $passed"
	done
	for c in $passed; do
		[ $c = 2002 ] && break
		try $c-933-long $LONG "$c 2093 933 0" "RAM $c, crossbar 933, $LONG seconds" || continue
		top=$c
		speed bandwidth-$c-933 "$c 2093 933 0" "RAM $c, crossbar 933"
		break
	done
fi

# the crossbar steps that failed, with more voltage
bar2=$bar
passed=
sleep 0.3
volts $RAM_MV $BAR2_MV
for b in 1066 1092 1118 1144; do
	ok bar-$b && continue
	try bar-$b-${BAR2_MV}mV $SEC "1794 1794 $b 0" "crossbar $b at $BAR2_MV mV, RAM 1794" || break
	passed="$b $passed"
done
for b in $passed; do
	try bar-$b-${BAR2_MV}mV-long $LONG "1794 1794 $b 0" "crossbar $b at $BAR2_MV mV, RAM 1794, $LONG seconds" || continue
	bar2=$b
	speed bandwidth-bar-$b "1794 1794 $b 0" "RAM 1794, crossbar $b"
	break
done
more=
[ $bar2 != $bar ] && more=", $bar2 at $BAR2_MV mV"
say "Holds: RAM $top at $RAM_MV mV, crossbar $bar at $BAR_MV mV$more."
say "Done."
finish 0

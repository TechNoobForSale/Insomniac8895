#!/system/bin/sh
# RAM test for the Galaxy S8 with the Insomniac kernel 0.2 or newer, needs root.
#   sh s8_ram.sh				checks 1794, 2002 and 2093 MHz for errors, then compares the speed
#   sh s8_ram.sh check <MHz> <seconds>	only the error check at one step
#   sh s8_ram.sh speed <MHz> <MHz> ...	only the speed, against the first step
# Nothing stays: at the end, and after every restart, the RAM is back at its old maximum.
# Every step is written to s8ram.txt before it is tried, so after a freeze the last
# line tells which one it was.
R=$S8_ROOT
D=$(cd "$(dirname "$0")" && pwd)
M=$R/sys/class/devfreq/17000010.devfreq_mif
LOG=$D/s8ram.txt
ROUNDS=${ROUNDS:-8}
SEC=${SEC:-60}

[ "$(id -u)" = 0 ] || { echo "This needs root: su -c \"sh $0\""; exit 1; }
case "$(cat $M/available_frequencies 2>/dev/null)" in *2093000*) ;; *) echo "This needs the Insomniac kernel 0.2 or newer."; exit 1;; esac
chmod 755 $D/s8ram
say() { echo "$@"; echo "$@" >> $LOG; sync; }
run() {
	"$D/s8ram" "$@" > $D/s8ram.out; rc=$?
	while IFS= read -r l; do say "$l"; done < $D/s8ram.out
	rm -f $D/s8ram.out
	return $rc
}
OLD=$(cat $M/max_freq)
finish() {
	trap - EXIT
	echo $OLD > $M/max_freq
	echo s8ram > $R/sys/power/wake_unlock
	say "RAM maximum is back at $((OLD / 1000)) MHz."
	exit ${1:-1}
}
trap finish INT TERM HUP EXIT
echo s8ram > $R/sys/power/wake_lock

check() {
	say ""
	say "Check at $1 MHz, $2 seconds, $(sed -n "s/^${1}000 \(.*\)...$/\1 mV/p" $M/volt_table)"
	run check $1 $2
	case $rc in
	0) return 0;;
	2) say "WRONG DATA at $1 MHz. Restart the phone now: wrong data can sit anywhere in the RAM.";;
	*) say "The test at $1 MHz stopped ($rc).";;
	esac
	finish $rc
}
speed() {
	say ""
	say "Speed, $ROUNDS rounds, the steps take turns. Don't touch the phone."
	run compare $ROUNDS "$@" || { say "The speed test stopped ($rc)."; finish $rc; }
}

say ""
say "=== $(date), $(uname -r), RAM maximum $((OLD / 1000)) MHz, battery $(cat $R/sys/class/power_supply/battery/capacity) %"
case $1 in
check) check $2 ${3:-$SEC};;
speed) shift; speed "$@";;
"")	check 1794 10
	check 2002 $SEC
	check 2093 $SEC
	speed 1794 1540 2002 2093;;
*)	echo "sh s8_ram.sh [check <MHz> <seconds> | speed <MHz> <MHz> ...]";;
esac
finish 0

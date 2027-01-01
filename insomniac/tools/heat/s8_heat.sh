#!/system/bin/sh
# Shows whether the heat limits work. As root:
#   s8_heat.sh [limit] [seconds]   loads all CPU cores (default 70 C, 30 s), then puts everything back
#   s8_heat.sh watch [seconds]     only looks, while a game or a benchmark runs (default 300 s)
# The first one locks the lowest clock to the highest, where the limit of A2N R66 and 1.0 did nothing.
P=${ROOT}/sys/power
G=${ROOT}/sys/kernel/gpu
C=${ROOT}/sys/devices/system/cpu
B=$C/cpu4/cpufreq
L=$C/cpu0/cpufreq

val() { # file name: the number behind [name]
	while read -r k v r; do [ "$k" = "[$2]" ] && { echo "$v"; return; }; done < "$1"
}
[ "$(id -u)" = 0 ] || { echo "This needs root."; exit 1; }
[ -w $P/cpu_dvfs_max_temp ] && [ -r $G/gpu_dvfs_max_temp ] || { echo "This kernel has no heat limit of A2N or Insomniac."; exit 1; }
echo "Kernel $(uname -r)"

line() { # second
	t=$(val $P/cpu_dvfs_max_temp cpu_temp)
	f=$(cat $B/scaling_cur_freq)
	l=$(cat $L/scaling_cur_freq)
	gt=$(val $G/gpu_dvfs_max_temp gpu_temp)
	gf=$(cat $G/gpu_clock)
	printf '%4s  %5s  %6s  %6s   %5s  %5s\n' "$1" "$t" $((f / 1000)) $((l / 1000)) "$gt" "$gf"
}
head1() {
	echo "CPU limit $(val $P/cpu_dvfs_max_temp max_temp_user) C, GPU limit $(val $G/gpu_dvfs_max_temp max_temp_user) C"
	echo "Big cores $(cat $B/scaling_min_freq) to $(cat $B/scaling_max_freq), small cores $(cat $L/scaling_min_freq) to $(cat $L/scaling_max_freq), GPU $(cat $G/gpu_min_clock) to $(cat $G/gpu_max_clock)"
	echo ' sec  CPU C     big   small   GPU C    GPU'
}

if [ "$1" = watch ]; then
	n=${2:-300}
	head1
	s=0 pc=0 pg=0
	trap 'echo; echo "Hottest reading: CPU $pc C, GPU $pg C"; exit 0' INT TERM HUP
	while [ $s -lt $n ]; do
		line $s
		[ "$t" -gt $pc ] && pc=$t
		[ "$gt" -gt $pg ] && pg=$gt
		s=$((s + 1)); sleep 1
	done
	echo "Hottest reading: CPU $pc C, GPU $pg C"
	exit 0
fi

lim=${1:-70}
n=${2:-30}
case $lim$n in *[!0-9]*) echo "Usage: s8_heat.sh [limit] [seconds]"; exit 1;; esac
if [ "$lim" -lt 60 ] || [ "$lim" -gt 100 ]; then echo "The limit has to be 60 to 100."; exit 1; fi

old=$(val $P/cpu_dvfs_max_temp max_temp_user)
bmin=$(cat $B/scaling_min_freq) lmin=$(cat $L/scaling_min_freq)
bmax=$(cat $B/scaling_max_freq) lmax=$(cat $L/scaling_max_freq)
jobs=
back() {
	trap '' INT TERM HUP
	[ -n "$jobs" ] && kill $jobs 2>/dev/null
	jobs=
	echo "$bmin" > $B/scaling_min_freq
	echo "$lmin" > $L/scaling_min_freq
	echo "$old" > $P/cpu_dvfs_max_temp
}
trap 'back; echo "Stopped, everything is put back."; exit 1' INT TERM HUP

echo "$bmax" > $B/scaling_min_freq
echo "$lmax" > $L/scaling_min_freq
echo "$lim" > $P/cpu_dvfs_max_temp
head1
for i in 1 2 3 4 5 6 7 8; do
	while :; do :; done &
	jobs="$jobs $!"
done
s=0 peak=0 low=$bmax hit=0
while [ $s -lt $n ]; do
	sleep 1
	s=$((s + 1))
	line $s
	[ "$f" -lt "$low" ] && low=$f
	[ "$t" -ge $((lim - 3)) ] && hit=1
	[ $s -gt 2 ] && [ "$t" -gt $peak ] && peak=$t
done
back
echo "Hottest reading after the first 2 s: $peak C. Slowest big clock: $((low / 1000)) of $((bmax / 1000)) MHz."
if [ $peak -gt $((lim + 3)) ]; then
	echo "BAD: the CPU went over the limit of $lim C."
elif [ $hit = 0 ]; then
	echo "The CPU never got to $lim C, so this says nothing. Try a lower limit."
elif [ "$low" -lt "$bmax" ]; then
	echo "OK: the limit of $lim C holds, also with the lowest clock locked to the highest."
else
	echo "UNCLEAR: it got close to $lim C but no lower clock was seen."
fi
echo "Everything is put back: limit $(val $P/cpu_dvfs_max_temp max_temp_user) C, lowest clocks $(cat $B/scaling_min_freq) and $(cat $L/scaling_min_freq)."

#!/bin/bash
# The CPU's heat limit on a PC: the real functions of the kernel tree (or of a commit,
# given as the first argument) with a simple model of a phone that gets hot.
cd "$(dirname "$0")/../../.." || exit 1
W=$(mktemp -d); trap 'rm -rf $W' EXIT
src() { if [ "$REV" ]; then git show "$REV:$1"; else cat "$1"; fi; }
REV=$1
fn() { # file, function names: prints the functions
	src "$1" > $W/f; shift
	for n; do awk -v n="$n" '
		!on && $0 ~ "^[a-z].*[ *]" n "\\(" { buf=$0; on=1; if ($0 ~ /;$/) on=0; else if ($0 ~ /\{/) body=1; next }
		on { buf=buf "\n" $0; if (!body && /;$/) { on=0; next } if (/^\{/) body=1; if (body && /^}/) { print buf; exit } }' $W/f; done
}
A=drivers/cpufreq/exynos-acme.c U=drivers/cpufreq/exynos-ufc.c
{
	cat insomniac/tests/heat/stubs.h
	src $U | grep -E '^#define (CPU_DVFS|FREQ_STEP_CL)'
	if src $U | grep -q insomniac_heat.h; then echo '#define NEW 1'; src include/soc/samsung/insomniac_heat.h; fi
	src $U | awk '/^static int cpu_dvfs_max_temp_user/ {on=1} /^ \* Log2 of/ {exit} on' | sed '$d'
	fn $U set_cpu_dvfs_limit cpu_dvfs_hard_limit set_cpu_heat_limit cpu_heat_step sanitize_cpu_dvfs
	fn drivers/cpufreq/freq_table.c cpufreq_frequency_table_target
	fn $A apply_pm_qos __exynos_cpufreq_target exynos_cpufreq_target
	fn drivers/cpufreq/cpufreq.c __cpufreq_driver_target
	fn $A update_freq need_update_freq exynos_cpufreq_pm_qos_callback
	fn $U cpu_dvfs_kthread
	cat insomniac/tests/heat/main.c
} > $W/t.c
gcc -O1 -g -w -o $W/t $W/t.c -lm || { cp $W/t.c /tmp/heat_t.c; exit 1; }
$W/t

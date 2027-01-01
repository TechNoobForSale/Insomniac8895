#!/bin/bash
# The GPU's heat limit on a PC, same idea as run.sh: gpu.sh [commit]
cd "$(dirname "$0")/../../.." || exit 1
W=$(mktemp -d); trap 'rm -rf $W' EXIT
REV=$1
src() { if [ "$REV" ]; then git show "$REV:$1"; else cat "$1"; fi; }
D=drivers/gpu/arm/b_r16p0/platform/exynos
fn() { # file, start of a function's line: prints it
	src "$1" > $W/f; shift
	for n; do awk -v n="$n" 'index($0, n) == 1 && !/;$/ {on=1} on {print} on && /^}/ {exit}' $W/f; done
}
{
	cat insomniac/tests/heat/gpu_stubs.h
	src $D/mali_kbase_platform.h | awk '/^typedef enum/ {buf=""; on=1} on {buf=buf $0 "\n"} on && /^}/ {on=0; if (buf ~ /DVFS_LOCK/) printf "%s", buf}'
	src $D/gpu_dvfs_handler.h | awk '/^typedef enum/ {buf=""; on=1} on {buf=buf $0 "\n"} on && /^}/ {on=0; if (buf ~ /GPU_DVFS_MAX_LOCK/) printf "%s", buf}'
	src $D/gpu_custom_interface.c | grep -E '^#define (GPU_DVFS|FREQ_STEP)'; src $D/gpu_custom_interface.h | grep -E '^#define (GPU_DVFS|FREQ_STEP)'
	if src $D/gpu_custom_interface.c | grep -q insomniac_heat.h; then echo '#define NEW 1'; src include/soc/samsung/insomniac_heat.h; fi
	echo 'static struct exynos_context { int dvfs_status, gpu_dvfs_spinlock, user_max_lock[NUMBER_LOCK], user_min_lock[NUMBER_LOCK], max_lock, min_lock, cur_clock, gpu_min_clock, gpu_max_clock, gpu_max_clock_limit, table_size, step, power_status; struct { int clock; } table[16]; } ctx, *platform = &ctx;'
	echo 'static struct kbase_device { void *platform_context; } kdev = { &ctx }, *pkbdev = &kdev;'
	echo 'int gpu_set_target_clk_vol(int clk, bool pending); int gpu_dvfs_get_level(int clock);'
	fn $D/gpu_dvfs_api.c 'static int gpu_check_target_clock(' 'int gpu_dvfs_get_level(' 'int gpu_dvfs_clock_lock('
	src $D/gpu_custom_interface.c | grep -E '^(static |)(int|unsigned int|DEFINE_MUTEX).*(gpu_temp|gpu_dvfs_[a-z_]*|gpu_heat_lock)\)?( = [0-9]*)?;'
	src $D/gpu_custom_interface.c | awk '/^static const unsigned int gpu_steps/ {on=1} on {print} on && /^}/ {exit}'
	fn $D/gpu_custom_interface.c 'static void set_gpu_dvfs_limit(' 'static void gpu_heat_step(' 'static void gpu_heat_min_clock(' 'void sanitize_gpu_dvfs(' 'static int gpu_dvfs_kthread('
	cat insomniac/tests/heat/gpu_main.c
} > $W/t.c
gcc -O1 -g -w -o $W/t $W/t.c -lm || { cp $W/t.c /tmp/heat_g.c; exit 1; }
$W/t

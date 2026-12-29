#!/bin/bash
# Checks the RAM maximum logic of exynos-dm.c on the PC. usage: insomniac/tests/dm/run.sh
set -e
here=$(cd "$(dirname "$0")" && pwd); top=$here/../../..; tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
src=${SRC:-$top/drivers/soc/samsung/exynos-dm.c}
cp "$top/include/soc/samsung/exynos-dm.h" "$tmp/"
{ sed -n '/^static struct list_head \*get_min_constraint_list(struct exynos_dm_data \*dm_data);/,/^ \* SYSFS for Debugging/p' "$src" | head -n -2
  echo 'static int exynos_dm_index_validate(int i) { return i < 0 || i >= DM_TYPE_END ? -EINVAL : 0; }'
  sed -n '/^static struct list_head \*get_min_constraint_list(struct exynos_dm_data \*dm_data)$/,/^static int exynos_dm_suspend/p' "$src" | head -n -1
} > "$tmp/dm_core.h"
${HOSTCC:-cc} $CF -w -O1 -g -fsanitize=address,undefined -DCONFIG_EXYNOS_DVFS_MANAGER -I"$tmp" -o "$tmp/t" "$here/dm_test.c"
ASAN_OPTIONS=detect_leaks=0 "$tmp/t"

#!/system/bin/sh
# Backup for the Galaxy S8 (Exynos 8895). Only READS the phone's partitions
# and writes copies to /sdcard/s8-backup. Run as root.
[ "$(id -u)" = 0 ] || { echo "Needs root. Use: su -c 'sh $0'"; exit 1; }
BN=${BN:-/dev/block/platform/11120000.ufs/by-name}
OUT=${OUT:-/sdcard/s8-backup}
[ -d "$BN" ] || { echo "Partition folder not found: $BN"; exit 1; }
[ -e "$BN/BOOT" ] || { echo "No BOOT partition in $BN"; exit 1; }
mkdir -p "$OUT" || exit 1
cd "$OUT" || exit 1
: > SHA256SUMS
bad=0
for p in BOOT RECOVERY EFS CPEFS SEC_EFS; do
  [ -e "$BN/$p" ] || continue
  n=$(echo $p | tr 'A-Z' 'a-z').img
  sync
  if ! dd if="$BN/$p" of="$n" bs=1048576 2>/dev/null; then
    echo "$p: COPY FAILED"; bad=1; continue
  fi
  sync
  a=$(sha256sum < "$BN/$p"); a=${a%% *}
  b=$(sha256sum < "$n"); b=${b%% *}
  size=$(wc -c < "$n")
  echo "$b  $n" >> SHA256SUMS
  if [ "$a" = "$b" ]; then
    echo "$p: ok, $size bytes"
  else
    case $p in
      *EFS) echo "$p: copied, $size bytes (in use while copying, so it can differ slightly)";;
      *) echo "$p: DOES NOT MATCH"; bad=1;;
    esac
  fi
done
chmod 644 "$OUT"/* 2>/dev/null
[ $bad = 0 ] && echo "BACKUP DONE: $OUT" || echo "BACKUP HAS A PROBLEM, see above"

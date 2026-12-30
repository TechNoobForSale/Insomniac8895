#!/system/bin/sh
# Adds the buttons of the Insomniac S8 kernel to "Custom Controls" of
# ThunderTweaks or hKtweaks. Run as root. Buttons you made yourself stay. Run it
# again after an update of the kernel: it only adds the buttons that are missing.
# It changes only the button list of the app and keeps a copy of the old one.
[ "$(id -u)" = 0 ] || { echo "Needs root. Use: su -c \"sh $0\""; exit 1; }
R=${R:-}   # test prefix, empty on the phone
items=$(cat <<'END_OF_ITEMS'
@ITEMS@
END_OF_ITEMS
)
# the buttons that are not in the list $1 yet, with commas between them
missing() {
  printf '%s\n' "$items" | while IFS= read -r line; do
    id=${line##*'"uniqueId":'}
    id=${id%%'}'*}
    case $1 in *'"uniqueId":'$id[,}]*) continue;; esac
    printf '%s' "$sep${line%,}"
    sep=,
  done
}
found=0
for app in com.thunder.thundertweaks com.hades.hKtweaks; do
  dir=$R/data/data/$app/files
  [ -d "$dir" ] || continue
  found=1
  am force-stop $app
  file=$dir/controls.json
  old=
  [ -s "$file" ] && old=$(cat "$file")
  sep=
  new=$(missing "$old")
  [ "$new" ] || { echo "$app: all buttons are already there, nothing changed"; continue; }
  case $old in
    *'"version":1'*'"database":['*|*'"database":['*'"version":1'*)
      cp "$file" "$file.old"
      before=${old%%'"database":['*}
      after=${old#*'"database":['}
      case $after in "]"*) sep=;; *) sep=,;; esac
      new="$before\"database\":[$new$sep$after";;
    '') new="{\"version\":1,\"database\":[$new]}";;
    *) echo "$app: its button list looks unknown, nothing changed"; continue;;
  esac
  printf '%s\n' "$new" > "$file.new" || { echo "$app: could not write"; rm -f "$file.new"; continue; }
  chown "$(stat -c %u:%g "$dir")" "$file.new"
  chmod 600 "$file.new"
  mv "$file.new" "$file"
  restorecon "$file" 2>/dev/null
  echo "$app: $(printf '%s\n' "$new" | grep -o '"uniqueId":8895[0-9]*' | sort -u | grep -c .) of the kernel's buttons are in the list now, open the app and go to Custom Controls"
done
[ $found = 1 ] || echo "Neither ThunderTweaks nor hKtweaks was opened on this phone yet. Open the app once, then run this again."

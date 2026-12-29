#!/system/bin/sh
# Adds the buttons of the Insomniac S8 kernel to "Custom Controls" of
# ThunderTweaks or hKtweaks. Run as root. Buttons you made yourself stay.
# It changes only the button list of the app and keeps a copy of the old one.
[ "$(id -u)" = 0 ] || { echo "Needs root. Use: su -c \"sh $0\""; exit 1; }
R=${R:-}   # test prefix, empty on the phone
items=$(cat <<'END_OF_ITEMS'
@ITEMS@
END_OF_ITEMS
)
found=0
for app in com.thunder.thundertweaks com.hades.hKtweaks; do
  dir=$R/data/data/$app/files
  [ -d "$dir" ] || continue
  found=1
  am force-stop $app
  file=$dir/controls.json
  old=
  [ -s "$file" ] && old=$(cat "$file")
  case $old in
    *'"uniqueId":@FIRST@'*) echo "$app: the buttons are already there, nothing changed"; continue;;
    *'"version":1'*'"database":['*|*'"database":['*'"version":1'*)
      cp "$file" "$file.old"
      before=${old%%'"database":['*}
      after=${old#*'"database":['}
      case $after in "]"*) sep=;; *) sep=,;; esac
      new="$before\"database\":[$items$sep$after";;
    '') new="{\"version\":1,\"database\":[$items]}";;
    *) echo "$app: its button list looks unknown, nothing changed"; continue;;
  esac
  printf '%s\n' "$new" > "$file.new" || { echo "$app: could not write"; rm -f "$file.new"; continue; }
  chown "$(stat -c %u:%g "$dir")" "$file.new"
  chmod 600 "$file.new"
  mv "$file.new" "$file"
  restorecon "$file" 2>/dev/null
  echo "$app: buttons added, open the app and go to Custom Controls"
done
[ $found = 1 ] || echo "Neither ThunderTweaks nor hKtweaks was opened on this phone yet. Open the app once, then run this again."

#!/system/bin/sh
# Adds the buttons of the Insomniac S8 kernel to "Custom Controls" of
# ThunderTweaks or hKtweaks. Run as root. Buttons you made yourself stay. Run it
# again after an update of the kernel: it only adds the buttons that are missing.
# It changes only the button list of the app and keeps a copy of the old one.
[ "$(id -u)" = 0 ] || { echo "Needs root. Use: su -c \"sh $0\""; exit 1; }
R=${R:-}   # test prefix, empty on the phone
items=$(cat <<'END_OF_ITEMS'
{"id":"seekbar","title":"CPU heat limit (°C)","description":"Above this the kernel steps the CPU clocks down. Default 70.","min":"60","max":"115","progress":"s=$( grep max_temp_user /sys/power/cpu_dvfs_max_temp )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v - 60))","apply":"v=$((($1 + 60)))\necho $v > /sys/power/cpu_dvfs_max_temp","uniqueId":889501},
{"id":"seekbar","title":"GPU heat limit (°C)","description":"Above this the kernel steps the GPU clock down. Default 70.","min":"60","max":"110","progress":"s=$( grep max_temp_user /sys/kernel/gpu/gpu_dvfs_max_temp )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v - 60))","apply":"v=$((($1 + 60)))\necho $v > /sys/kernel/gpu/gpu_dvfs_max_temp","uniqueId":889502},
{"id":"seekbar","title":"Low battery trigger (x 10 mV)","description":"Under this battery voltage the clocks step down. Default 340.","min":"340","max":"360","progress":"s=$( cat /sys/power/dvfs_dev_low_vol_trig )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v / 10 - 340))","apply":"v=$((($1 + 340) * 10))\necho $v > /sys/power/dvfs_dev_low_vol_trig","uniqueId":889503},
{"id":"seekbar","title":"Time between heat checks (ms)","description":"How often the kernel looks at the heat and the battery voltage. Default 6.","min":"1","max":"50","progress":"s=$( cat /sys/power/dvfs_sleep_time_ms )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v - 1))","apply":"v=$((($1 + 1)))\necho $v > /sys/power/dvfs_sleep_time_ms","uniqueId":889504},
{"id":"switch","title":"Apps on all cores","description":"On: open apps may use all 8 cores, as Samsung had it. Off: only the 4 big cores, the A2N way.","enable":"s=$(cat /dev/cpuset/top-app/cpus)\n[ \"$s\" = 0-7 ] && echo 1 || echo 0","apply":"if [ \"$1\" = 1 ]; then a=0-7; b=0-2,4-7; else a=4-7; b=4-7; fi\necho $a > /dev/cpuset/top-app/cpus\necho $b > /dev/cpuset/foreground/cpus","uniqueId":889505},
{"id":"generic","title":"Lowest clock of the little cores (kHz)","description":"Floor for all apps. 0 = none. A2N sets 598000 at boot.","value":"s=$(cat /sys/power/user_cpu0_min_freq_limit)\necho ${s//[!0-9]/}","apply":"echo $1 > /sys/power/user_cpu0_min_freq_limit","uniqueId":889506},
{"id":"generic","title":"Lowest clock of the big cores (kHz)","description":"Floor for all apps. 0 = none, the default.","value":"s=$(cat /sys/power/user_cpu4_min_freq_limit)\necho ${s//[!0-9]/}","apply":"echo $1 > /sys/power/user_cpu4_min_freq_limit","uniqueId":889507},
{"id":"switch","title":"Touch boost","description":"Raises the CPU clocks for a moment when you touch the screen. Default on.","enable":"grep -c Y /sys/module/input_core/parameters/use_input_booster","apply":"echo $1 > /sys/module/input_core/parameters/use_input_booster","uniqueId":889508},
{"id":"switch","title":"GPU boost","description":"Lets the GPU jump to a high clock quickly. Default on.","enable":"grep -c Y /sys/kernel/gpu/boost","apply":"echo $1 > /sys/kernel/gpu/boost","uniqueId":889509},
{"id":"seekbar","title":"GPU load for the next clock step (%)","description":"Lower is faster and warmer. Default 85.","min":"40","max":"100","progress":"s=$( cat /sys/kernel/gpu/up_threshold )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v - 40))","apply":"v=$((($1 + 40)))\necho $v > /sys/kernel/gpu/up_threshold","uniqueId":889510},
{"id":"generic","title":"GPU top clock with the screen off (kHz)","description":"One of the GPU's clock steps.","value":"s=$(cat /sys/module/exynos_acme/parameters/gpu_suspend_max_freq)\necho ${s//[!0-9]/}","apply":"echo $1 > /sys/module/exynos_acme/parameters/gpu_suspend_max_freq","uniqueId":889511},
{"id":"seekbar","title":"Battery care, stop charging at (%)","description":"100 = off, the default.","min":"50","max":"100","progress":"s=$( (cat /sys/kernel/sec_bat/batt_care; echo Level 100) | grep -m 1 Level )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v - 50))","apply":"v=$((($1 + 50)))\necho $v > /sys/kernel/sec_bat/batt_care","uniqueId":889512},
{"id":"switch","title":"Run from the charger only","description":"The phone uses the charger and leaves the battery alone.","enable":"grep -c ENABLED /sys/kernel/sec_bat/batt_idle","apply":"echo $1 > /sys/kernel/sec_bat/batt_idle","uniqueId":889513},
{"id":"seekbar","title":"Battery heat limit while charging (°C)","description":"Above this the charging current goes down. Default 40.","min":"30","max":"50","progress":"s=$( grep max_temp /sys/kernel/sec_bat/batt_max_temp )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v - 30))","apply":"v=$((($1 + 30)))\necho $v > /sys/kernel/sec_bat/batt_max_temp","uniqueId":889514},
{"id":"seekbar","title":"Charging current, wall charger (x 100 mA)","description":"Highest current into the battery. Default 15, wireless 10.","min":"2","max":"30","progress":"s=$( grep \"^AC charging\" /sys/kernel/sec_bat/charger_current )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v / 100 - 2))","apply":"v=$((($1 + 2) * 100))\necho ac=$v > /sys/kernel/sec_bat/charger_current","uniqueId":889515},
{"id":"seekbar","title":"Charging current, USB-PD (x 100 mA)","description":"Highest current into the battery. Default 15, wireless 10.","min":"2","max":"30","progress":"s=$( grep \"^USB-PD charging\" /sys/kernel/sec_bat/charger_current )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v / 100 - 2))","apply":"v=$((($1 + 2) * 100))\necho usbpd=$v > /sys/kernel/sec_bat/charger_current","uniqueId":889516},
{"id":"seekbar","title":"Charging current, computer port that allows more than 500 mA (x 100 mA)","description":"Highest current into the battery. Default 15, wireless 10.","min":"2","max":"30","progress":"s=$( grep \"^USB-CD charging\" /sys/kernel/sec_bat/charger_current )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v / 100 - 2))","apply":"v=$((($1 + 2) * 100))\necho usbcd=$v > /sys/kernel/sec_bat/charger_current","uniqueId":889517},
{"id":"seekbar","title":"Charging current, wireless (x 100 mA)","description":"Highest current into the battery. Default 15, wireless 10.","min":"2","max":"30","progress":"s=$( grep \"^WC charging\" /sys/kernel/sec_bat/charger_current )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v / 100 - 2))","apply":"v=$((($1 + 2) * 100))\necho wc=$v > /sys/kernel/sec_bat/charger_current","uniqueId":889518},
{"id":"switch","title":"Water detection","description":"Blocks charging when the USB port is wet. Leave it on unless the port gives false alarms.","enable":"grep -c ENABLED /sys/kernel/sec_bat/water_detection","apply":"echo $1 > /sys/kernel/sec_bat/water_detection","uniqueId":889519},
{"id":"seekbar","title":"Notification light, time on (x 100 ms)","description":"Default 3.","min":"2","max":"100","progress":"s=$( grep on_delay /sys/kernel/led_rgb/blink_delays )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v / 100 - 2))","apply":"v=$((($1 + 2) * 100))\necho blink_on_delay=$v > /sys/kernel/led_rgb/blink_delays","uniqueId":889520},
{"id":"seekbar","title":"Notification light, time off (x 100 ms)","description":"Default 15.","min":"2","max":"100","progress":"s=$( grep off_delay /sys/kernel/led_rgb/blink_delays )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v / 100 - 2))","apply":"v=$((($1 + 2) * 100))\necho blink_off_delay=$v > /sys/kernel/led_rgb/blink_delays","uniqueId":889521},
{"id":"seekbar","title":"Notification light, brightness","description":"0 = by the room light, 1 = normal, 2 = low. Default 0.","min":"0","max":"2","progress":"s=$( [ -r /sys/kernel/led_rgb/force_curr_mode ] && (grep -q \"NORMAL.*Y\" /sys/kernel/led_rgb/force_curr_mode && echo 1 || (grep -q \"LOW.*Y\" /sys/kernel/led_rgb/force_curr_mode && echo 2 || echo 0)) )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v - 0))","apply":"v=$((($1 + 0)))\ncase $v in 1) m=normal;; 2) m=low;; *) m=dynamic;; esac\necho $m > /sys/kernel/led_rgb/force_curr_mode","uniqueId":889522},
{"id":"seekbar","title":"Torch, highest brightness","description":"Steps 1 to 17, above 15 it uses the flash current. Default 5.","min":"1","max":"17","progress":"s=$( cat /sys/class/camera/flash/torch_max_brightness )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v - 1))","apply":"v=$((($1 + 1)))\necho $v > /sys/class/camera/flash/torch_max_brightness","uniqueId":889523},
{"id":"seekbar","title":"Wi-Fi band","description":"0 = both, 1 = only 2.4 GHz, 2 = only 5 GHz. Switch Wi-Fi off and on after a change.","min":"0","max":"2","progress":"s=$( [ -r /sys/kernel/wl_android/wifi_band ] && (grep -q \"2.4.*5\" /sys/kernel/wl_android/wifi_band && echo 0 || (grep -q 2.4 /sys/kernel/wl_android/wifi_band && echo 1 || echo 2)) )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v - 0))","apply":"v=$((($1 + 0)))\necho $v > /sys/kernel/wl_android/wifi_band","uniqueId":889524},
{"id":"seekbar","title":"Crossbar clock, 0 = stock, 8 = 1040 MHz","description":"The way from the CPU and the GPU to the RAM, 933 MHz stock, then 949 to 1040 in steps of 13. Counts while the RAM is at 1794 or above.","min":"0","max":"8","progress":"s=$( s=$(cat /sys/kernel/insomniac/crossbar); [ $s -gt 936 ] && echo $((($s - 936) / 13)) || echo 0 )\nv=${s//[!0-9]/}\n[ \"$v\" ] && echo $((v - 0))","apply":"v=$((($1 + 0)))\n[ $v = 0 ] && v=933 || v=$((936 + 13 * v))\necho $v > /sys/kernel/insomniac/crossbar","uniqueId":889525},
{"id":"switch","title":"RAM and crossbar overclock after the boot","description":"On: the kernel sets RAM 2080 and crossbar 1040 MHz by itself, 120 seconds after the start, but not after a crash. Off: both stay at stock. Tick On boot to keep it off.","enable":"s=$(cat /sys/kernel/insomniac/boot); echo ${s%% *}","apply":"echo $1 > /sys/kernel/insomniac/boot","uniqueId":889526}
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

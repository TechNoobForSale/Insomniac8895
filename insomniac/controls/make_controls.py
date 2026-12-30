#!/usr/bin/env python3
"""Buttons for ThunderTweaks and hKtweaks ("Custom Controls") for the settings
of this kernel that the apps have no page for.

usage: make_controls.py <output folder> [settings.json]

Writes one .json per button (the app imports them one at a time) and
s8_controls.sh, which puts all of them into the app at once.
settings.json is optional, {"<button>": <value>}: those buttons get "on boot"
switched on with that value.

Rules of the apps, from their source:
- a script is written to a file with echo '...', so no ' and no \\ in it
- a slider gives and takes the POSITION, counted from 0, not the value
- a script's output has to be only the number
"""
import json, os, sys

BAT, GPU, LED, CPU = "/sys/kernel/sec_bat/", "/sys/kernel/gpu/", "/sys/kernel/led_rgb/", "/sys/power/"
BAR = "/sys/kernel/insomniac/crossbar"
BOOT = "/sys/kernel/insomniac/boot"
WIFI = "/sys/kernel/wl_android/wifi_band"


def slider(title, text, lo, hi, read, write, unit=1):
    """read: command that prints the value, write: command that uses $v"""
    div = f" / {unit}" if unit > 1 else ""
    mul = f" * {unit}" if unit > 1 else ""
    return dict(id="seekbar", title=title, description=text, min=str(lo), max=str(hi),
                progress=f's=$( {read} )\nv=${{s//[!0-9]/}}\n[ "$v" ] && echo $((v{div} - {lo}))',
                apply=f"v=$((($1 + {lo}){mul}))\n{write}",
                _arg=lambda v: str(v // unit - lo))


def switch(title, text, read, write):
    """read: command that prints 1 or 0"""
    return dict(id="switch", title=title, description=text, enable=read, apply=write, _arg=str)


def number(title, text, read, write):
    return dict(id="generic", title=title, description=text, value=f"s=$({read})\necho ${{s//[!0-9]/}}", apply=write, _arg=str)


def current(name, key, line):
    return slider(f"Charging current, {name} (x 100 mA)", "Highest current into the battery. Default 15, wireless 10.",
                  2, 30, f'grep "^{line} charging" {BAT}charger_current', f"echo {key}=$v > {BAT}charger_current", 100)


CONTROLS = {
    "cpu_heat_limit": slider("CPU heat limit (°C)", "Above this the kernel steps the CPU clocks down. Default 70.",
                             60, 115, f"grep max_temp_user {CPU}cpu_dvfs_max_temp", f"echo $v > {CPU}cpu_dvfs_max_temp"),
    "gpu_heat_limit": slider("GPU heat limit (°C)", "Above this the kernel steps the GPU clock down. Default 70.",
                             60, 110, f"grep max_temp_user {GPU}gpu_dvfs_max_temp", f"echo $v > {GPU}gpu_dvfs_max_temp"),
    "low_battery_trigger": slider("Low battery trigger (x 10 mV)", "Under this battery voltage the clocks step down. Default 340.",
                                  340, 360, f"cat {CPU}dvfs_dev_low_vol_trig", f"echo $v > {CPU}dvfs_dev_low_vol_trig", 10),
    "limit_check_time": slider("Time between heat checks (ms)", "How often the kernel looks at the heat and the battery voltage. Default 6.",
                               1, 50, f"cat {CPU}dvfs_sleep_time_ms", f"echo $v > {CPU}dvfs_sleep_time_ms"),
    "all_cores_for_apps": switch("Apps on all cores", "On: open apps may use all 8 cores, as Samsung had it. Off: only the 4 big cores, the A2N way.",
                                 "s=$(cat /dev/cpuset/top-app/cpus)\n[ \"$s\" = 0-7 ] && echo 1 || echo 0",
                                 "if [ \"$1\" = 1 ]; then a=0-7; b=0-2,4-7; else a=4-7; b=4-7; fi\n"
                                 "echo $a > /dev/cpuset/top-app/cpus\necho $b > /dev/cpuset/foreground/cpus"),
    "little_floor": number("Lowest clock of the little cores (kHz)", "Floor for all apps. 0 = none. A2N sets 598000 at boot.",
                           f"cat {CPU}user_cpu0_min_freq_limit", f"echo $1 > {CPU}user_cpu0_min_freq_limit"),
    "big_floor": number("Lowest clock of the big cores (kHz)", "Floor for all apps. 0 = none, the default.",
                        f"cat {CPU}user_cpu4_min_freq_limit", f"echo $1 > {CPU}user_cpu4_min_freq_limit"),
    "touch_boost": switch("Touch boost", "Raises the CPU clocks for a moment when you touch the screen. Default on.",
                          "grep -c Y /sys/module/input_core/parameters/use_input_booster",
                          "echo $1 > /sys/module/input_core/parameters/use_input_booster"),
    "gpu_boost": switch("GPU boost", "Lets the GPU jump to a high clock quickly. Default on.",
                        f"grep -c Y {GPU}boost", f"echo $1 > {GPU}boost"),
    "gpu_up_threshold": slider("GPU load for the next clock step (%)", "Lower is faster and warmer. Default 85.",
                               40, 100, f"cat {GPU}up_threshold", f"echo $v > {GPU}up_threshold"),
    "gpu_screen_off_max": number("GPU top clock with the screen off (kHz)", "One of the GPU's clock steps.",
                                 "cat /sys/module/exynos_acme/parameters/gpu_suspend_max_freq",
                                 "echo $1 > /sys/module/exynos_acme/parameters/gpu_suspend_max_freq"),
    "battery_care": slider("Battery care, stop charging at (%)", "100 = off, the default.",
                           50, 100, f"(cat {BAT}batt_care; echo Level 100) | grep -m 1 Level", f"echo $v > {BAT}batt_care"),
    "battery_idle": switch("Run from the charger only", "The phone uses the charger and leaves the battery alone.",
                           f"grep -c ENABLED {BAT}batt_idle", f"echo $1 > {BAT}batt_idle"),
    "battery_max_temp": slider("Battery heat limit while charging (°C)", "Above this the charging current goes down. Default 40.",
                               30, 50, f"grep max_temp {BAT}batt_max_temp", f"echo $v > {BAT}batt_max_temp"),
    "charge_ac": current("wall charger", "ac", "AC"),
    "charge_usbpd": current("USB-PD", "usbpd", "USB-PD"),
    "charge_usbcd": current("computer port that allows more than 500 mA", "usbcd", "USB-CD"),
    "charge_wireless": current("wireless", "wc", "WC"),
    "water_detection": switch("Water detection", "Blocks charging when the USB port is wet. Leave it on unless the port gives false alarms.",
                              f"grep -c ENABLED {BAT}water_detection", f"echo $1 > {BAT}water_detection"),
    "led_on_time": slider("Notification light, time on (x 100 ms)", "Default 3.", 2, 100,
                          f"grep on_delay {LED}blink_delays", f"echo blink_on_delay=$v > {LED}blink_delays", 100),
    "led_off_time": slider("Notification light, time off (x 100 ms)", "Default 15.", 2, 100,
                           f"grep off_delay {LED}blink_delays", f"echo blink_off_delay=$v > {LED}blink_delays", 100),
    "led_brightness": slider("Notification light, brightness", "0 = by the room light, 1 = normal, 2 = low. Default 0.", 0, 2,
                             f"[ -r {LED}force_curr_mode ] && (grep -q \"NORMAL.*Y\" {LED}force_curr_mode && echo 1 || (grep -q \"LOW.*Y\" {LED}force_curr_mode && echo 2 || echo 0))",
                             f"case $v in 1) m=normal;; 2) m=low;; *) m=dynamic;; esac\necho $m > {LED}force_curr_mode"),
    "torch_brightness": slider("Torch, highest brightness", "Steps 1 to 17, above 15 it uses the flash current. Default 5.", 1, 17,
                               "cat /sys/class/camera/flash/torch_max_brightness", "echo $v > /sys/class/camera/flash/torch_max_brightness"),
    "wifi_band": slider("Wi-Fi band", "0 = both, 1 = only 2.4 GHz, 2 = only 5 GHz. Switch Wi-Fi off and on after a change.", 0, 2,
                        f"[ -r {WIFI} ] && (grep -q \"2.4.*5\" {WIFI} && echo 0 || (grep -q 2.4 {WIFI} && echo 1 || echo 2))",
                        f"echo $v > {WIFI}"),
    # new ones at the end, the numbers of the others have to stay
    "crossbar": slider("Crossbar clock, 0 = stock, 8 = 1040 MHz", "The way from the CPU and the GPU to the RAM, 933 MHz stock, then 949 to 1040 in steps of 13. Counts while the RAM is at 1794 or above.",
                       0, 8, f"s=$(cat {BAR}); [ $s -gt 936 ] && echo $((($s - 936) / 13)) || echo 0",
                       f"[ $v = 0 ] && v=933 || v=$((936 + 13 * v))\necho $v > {BAR}"),
    "overclock_after_boot": switch("RAM and crossbar overclock after the boot", "On: the kernel sets RAM 2080 and crossbar 1040 MHz by itself, 120 seconds after the start, but not after a crash. Off: both stay at stock. Tick On boot to keep it off.",
                                   f"s=$(cat {BOOT}); echo ${{s%% *}}", f"echo $1 > {BOOT}"),
}

FIRST_ID = 889501  # the apps use 1 to 10000 for buttons made by hand


def main():
    out = sys.argv[1]
    mine = json.load(open(sys.argv[2])) if len(sys.argv) > 2 else {}
    os.makedirs(out, exist_ok=True)
    assert not set(mine) - set(CONTROLS), set(mine) - set(CONTROLS)
    items = []
    for n, (name, c) in enumerate(CONTROLS.items()):
        arg = c["_arg"]
        c = {k: v for k, v in c.items() if k != "_arg"}
        for key in ("progress", "enable", "value", "apply"):
            assert not set("'\\") & set(c.get(key, "")), (name, key)
        if not mine:
            with open(os.path.join(out, name + ".json"), "w") as f:
                json.dump({"version": 1, "control": c}, f, indent=1, ensure_ascii=False)
                f.write("\n")
        c["uniqueId"] = FIRST_ID + n
        if name in mine:
            c["onboot"] = True
            c["arguments"] = arg(mine[name])
        items.append(json.dumps(c, ensure_ascii=False, separators=(",", ":")))
    here = os.path.dirname(os.path.abspath(__file__))
    body = open(os.path.join(here, "install.sh")).read()
    with open(os.path.join(out, "s8_controls.sh"), "w") as f:
        f.write(body.replace("@ITEMS@", ",\n".join(items)).replace("@FIRST@", str(FIRST_ID)))


main()

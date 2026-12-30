# Buttons for ThunderTweaks and hKtweaks

26 buttons for the settings of this kernel that the two apps have no page for. They appear in the app under Custom Controls.

- **All at once:** `buttons/s8_controls.sh`. Open the app once, copy the file to the phone and run it as root: `su -c "sh /data/local/tmp/s8_controls.sh"`. Buttons you made yourself stay. After a kernel update, run the new file again: it only adds the buttons that are missing.
- **One at a time:** in the app, Custom Controls, +, Import, and pick a file from `buttons/`.

Nothing is changed until you move a button, and no button is set at boot unless you tick "On boot" in the menu of a button.

`make_controls.py` writes the files in `buttons/`. With a second argument, a file such as `{"cpu_heat_limit": 95}`, those buttons come with "On boot" already ticked.

## The buttons

| Button | What it does |
|---|---|
| CPU heat limit (°C) | Above this the kernel steps the CPU clocks down. Default 70. |
| GPU heat limit (°C) | Above this the kernel steps the GPU clock down. Default 70. |
| Low battery trigger (x 10 mV) | Under this battery voltage the clocks step down. Default 340. |
| Time between heat checks (ms) | How often the kernel looks at the heat and the battery voltage. Default 6. |
| Apps on all cores | On: open apps may use all 8 cores, as Samsung had it. Off: only the 4 big cores, the A2N way. |
| Lowest clock of the little cores (kHz) | Floor for all apps. 0 = none. A2N sets 598000 at boot. |
| Lowest clock of the big cores (kHz) | Floor for all apps. 0 = none, the default. |
| Touch boost | Raises the CPU clocks for a moment when you touch the screen. Default on. |
| GPU boost | Lets the GPU jump to a high clock quickly. Default on. |
| GPU load for the next clock step (%) | Lower is faster and warmer. Default 85. |
| GPU top clock with the screen off (kHz) | One of the GPU's clock steps. |
| Battery care, stop charging at (%) | 100 = off, the default. |
| Run from the charger only | The phone uses the charger and leaves the battery alone. |
| Battery heat limit while charging (°C) | Above this the charging current goes down. Default 40. |
| Charging current, wall charger (x 100 mA) | Highest current into the battery. Default 15, wireless 10. |
| Charging current, USB-PD (x 100 mA) | Highest current into the battery. Default 15, wireless 10. |
| Charging current, computer port that allows more than 500 mA (x 100 mA) | Highest current into the battery. Default 15, wireless 10. |
| Charging current, wireless (x 100 mA) | Highest current into the battery. Default 15, wireless 10. |
| Water detection | Blocks charging when the USB port is wet. Leave it on unless the port gives false alarms. |
| Notification light, time on (x 100 ms) | Default 3. |
| Notification light, time off (x 100 ms) | Default 15. |
| Notification light, brightness | 0 = by the room light, 1 = normal, 2 = low. Default 0. |
| Torch, highest brightness | Steps 1 to 17, above 15 it uses the flash current. Default 5. |
| Wi-Fi band | 0 = both, 1 = only 2.4 GHz, 2 = only 5 GHz. Switch Wi-Fi off and on after a change. |
| Crossbar clock, 0 = stock, 8 = 1040 MHz | The way from the CPU and the GPU to the RAM, 933 MHz stock, then 949 to 1040 in steps of 13. Counts while the RAM is at 1794 or above. |
| RAM and crossbar overclock after the boot | On: the kernel sets RAM 2080 and crossbar 1040 MHz by itself, 120 seconds after the start, but not after a crash. Off: both stay at stock. Tick On boot to keep it off. |

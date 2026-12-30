# Buttons for ThunderTweaks and hKtweaks

26 buttons for the settings of this kernel that the two apps have no page for. They appear in the app under Custom Controls.

- **All at once:** `buttons/s8_controls.sh`. Open the app once, copy the file to the phone and run it as root: `su -c "sh /data/local/tmp/s8_controls.sh"`. Buttons you made yourself stay.
- **One at a time:** in the app, Custom Controls, +, Import, and pick a file from `buttons/`.

Nothing is changed until you move a button, and no button is set at boot unless you tick "On boot" in the menu of a button.

`make_controls.py` writes the files in `buttons/`. With a second argument, a file such as `{"cpu_heat_limit": 95}`, those buttons come with "On boot" already ticked.

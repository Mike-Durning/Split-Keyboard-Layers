# Kyria I · Optimized build of splitkb’s Vial Full firmware

We built on [splitkb’s Vial Full configuration and Vial-QMK](BUILD.md#inputs) for the wired Kyria rev3.1. **Both halves of this keyboard run the modified build, Kyria I.** It keeps the original typing layers and settings format while changing how the keyboard scans switches, filters bounce, exchanges key presses and updates the OLEDs. [See what we reused and changed](COMPARISON.md#how-much-of-the-firmware-changed).

**The two UF2 files are separate firmware builds.** Use `Kyria-rev3-ElitePi-I-BOTH.uf2` on both Elite-Pi RP2040 controllers to match this setup. The [original splitkb Vial Full image](#restore-the-original-firmware) is here for comparison and rollback. The builds use different split protocols, so keep both halves on the same image. Either half can host USB.

Kyria I starts in **Keyboard** on every power-up. Vial keeps its eight typing layers and encoder assignments. RGB lighting is disabled. The Windows app selects **Melee**, the one game profile included in Kyria I. Its 24 bindings read physical switches independently of the typing layout. The right Space position becomes A. The other 26 positions stay silent in Melee.

## Downloads

| File | Use |
|---|---|
| [**Kyria I · optimized Vial Full build**](https://github.com/Mike-Durning/Split-Keyboard-Layers/raw/refs/heads/main/firmware/kyria-i/downloads/Kyria-rev3-ElitePi-I-BOTH.uf2) | Copy this UF2 to each Elite-Pi separately. |
| [**Kyria I Mode for Windows**](https://github.com/Mike-Durning/Split-Keyboard-Layers/raw/refs/heads/main/firmware/kyria-i/downloads/Kyria-I-Mode.exe) | Switch between typing and Melee. The program is unsigned. [Source](recorder/ModeForm.cs) |
| [Interactive switch map](https://github.com/Mike-Durning/Split-Keyboard-Layers/raw/refs/heads/main/firmware/kyria-i/Controls.html) | Save the HTML file and open it locally. [Text version](MELEE.md#physical-controls) |
| [Dolphin DInput profile](https://github.com/Mike-Durning/Split-Keyboard-Layers/raw/refs/heads/main/firmware/kyria-i/Kyria-I.ini) | Optional starting point. Follow the [Dolphin and Slippi instructions](MELEE.md#dolphin-and-slippi) to check the device and axes. |

Check the [SHA-256 hashes](SHA256SUMS.txt) before flashing. In PowerShell, run `Get-FileHash .\Kyria-rev3-ElitePi-I-BOTH.uf2` in the download directory. For this release the hash starts with `8F64D24F`.

## Install on both halves

1. Save the current layout in Vial. Back up both USB orientations if they have different settings. Close Vial.
2. **Unplug USB before connecting or disconnecting the split cable.** Separate the halves while unpowered. See [Splitkb's cable precautions](https://docs.splitkb.com/troubleshooting/one-half).
3. Hold **BOOT** on one Elite-Pi while connecting USB, then release it. Copy the Kyria I UF2 to **RPI-RP2**. Wait for the drive to disappear and the controller to restart. Unplug USB. Repeat on the other half using the same UF2. [Elite-Pi flashing guide](https://docs.splitkb.com/product-guides/elite-pi/flashing)
4. With USB disconnected, reconnect the split cable. Plug USB into one half. Check typing on each side, Vial layers, encoders and both displays. Keep the halves on matching firmware.

## Switch modes

Close Vial, release all keys and open **Kyria-I-Mode.exe** with the mouse. Select **Gaming Controller · Melee** and wait for both halves to confirm. The USB-side OLED should show Melee. **Check mode** reads the selection. Closing the program keeps that choice until the next power cycle.

Select **Keyboard** with the mouse to type again. If the app is unavailable, leave the split cable in place and reconnect USB with the keys released. The selection is temporary. No keyboard shortcut or extra typing layer is required.

See [all 24 assignments](MELEE.md) for the analog modifiers, shield pressures and horizontal reactivation. For local movement, connect USB to the left. The right thumb then crosses the split link.

## Restore the original firmware

The [original splitkb Vial Full UF2](https://github.com/Mike-Durning/Split-Keyboard-Layers/raw/refs/heads/main/firmware/kyria-i/downloads/Kyria-rev3-ElitePi-Stock.uf2) (`Kyria-rev3-ElitePi-Stock.uf2`) restores the stock keyboard and its lighting driver. Check that the board is suitable for that driver, especially after LED removal. Use the installation steps above with the stock file on **both** controllers. It has no Melee mode. Retain your Vial backup in case you need to restore the layout.

## Performance compared with stock

Original Vial Full used **one core per Elite-Pi** for scanning and the rest of the keyboard work. Kyria I dedicates Core 1 to scanning and debounce while Core 0 handles QMK, the split link, displays and USB. Both builds use a 1 ms USB keyboard polling interval.

| Measurement | Original Vial Full | Kyria I |
|---|---:|---:|
| USB half · scans/s | 1,399 | **8,000** |
| Remote half · scans/s | 2,495 | **8,000** |
| Clean press · added debounce in replay | 4.56 ms average | **0 ms** |
| Left press · detecting scan to Windows recorder | Unmeasured | **0.813 ms** |
| Right press · detecting scan to Windows recorder | Unmeasured | **1.324 ms** |

The stock-derived diagnostic ran rapid typing with USB on the right. The Kyria I Melee recording used USB on the left and Windows High performance. The press means include all 20 presses per hand. Immediate acceptance in the replay removes the debounce wait. A matched hardware measurement of the total improvement is still missing.

## Results and development

- [Stock comparison and measured latency](COMPARISON.md) separates switch filtering in emulation from physical Melee results.
- [Shared profile guide](PROFILES.md) explains the [master](profiles/master.json), [Melee overrides](profiles/games/melee.json) and [resolved controls](Resolved.md).
- [Architecture](ARCHITECTURE.md) and [build instructions](BUILD.md) cover the firmware overlay, matched Windows software, pinned dependencies and tests. Source additions are [GPL-2.0-or-later](COPYING.md). Upstream components retain their respective licenses.

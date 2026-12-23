# Kyria I · Optimizing splitkb’s Vial Full firmware

We started with [splitkb’s original Vial Full firmware](https://github.com/splitkb/qmk_userspace/tree/363a2f5afb7ae6034d8ed99bc29e15b988c059ff/keyboards/splitkb/kyria/rev3/keymaps/vial_full) for the [Kyria rev3.1](https://splitkb.com/products/kyria-rev3) and built on it to optimize key scanning, debounce and communication between halves. **Kyria I is the name we use for the modified build running on both halves of this keyboard.**

| Firmware | UF2 file | Use |
|---|---|---|
| **[Kyria I · optimized Vial Full build](firmware/kyria-i/README.md#downloads)** | `Kyria-rev3-ElitePi-I-BOTH.uf2` | **Installed on both Elite-Pi controllers** |
| [Vial Full · splitkb’s original firmware](firmware/kyria-i/README.md#restore-the-original-firmware) | `Kyria-rev3-ElitePi-Stock.uf2` | Comparison and rollback only |

Both builds start from [the same Vial-QMK revision and splitkb keymap](firmware/kyria-i/BUILD.md#inputs). QMK still handles layers, tap-hold keys, combos and macros. We kept all eight Vial layers, both encoder mappings and the saved settings format. [See how much of the firmware changed](firmware/kyria-i/COMPARISON.md#how-much-of-the-firmware-changed).

[Firmware and setup](firmware/kyria-i/README.md) · [Melee controls](firmware/kyria-i/MELEE.md#physical-controls) · [Changes and measurements](firmware/kyria-i/COMPARISON.md#what-changed) · [Build from source](firmware/kyria-i/BUILD.md)

## What changed

- **Key scanning.** We moved scanning and debounce to the second RP2040 core on each half. Each switch has its own filter, so pressing another key can’t restart the first key’s debounce timer.
- **Split cable and displays.** The halves now queue and acknowledge changes. OLED writes run in small batches. RGB lighting is disabled.
- **Controller support.** We used QMK’s USB joystick support to add a Melee profile with 24 bindings, analog modifiers and horizontal reactivation.
- **Timing.** Firmware counters and Windows tools measure scanning, split communication and USB delivery separately.

**Keyboard** and **Melee** are modes within Kyria I. The keyboard boots in Keyboard mode. The Windows app switches to Melee without reflashing or editing the typing layout. The same right thumb key can type Space in Keyboard and act as the A button in Melee.

### Original Vial Full vs Kyria I

The original Vial Full build used **one of the two RP2040 cores on each half**. Core 0 scanned the keys and handled communication between halves, lighting and displays. The next scan had to wait for that work to finish. In the rapid-input test, [split communication took 64% of the USB half’s loop time](firmware/kyria-i/COMPARISON.md#how-the-two-cores-are-used).

**Kyria I uses both cores on each half.** Core 1 scans the keys every 125 µs, filters switch bounce and queues changes. Core 0 handles QMK, the split link, the displays and USB. Both halves reached 8,000 scans/s without overclocking or changing the 1 ms USB keyboard polling interval.

| Performance per half | Original Vial Full | Kyria I |
|---|---:|---:|
| Cores used | 1 of 2 | **2 of 2** |
| USB half · scans per second | 1,399 | **8,000** |
| Remote half · scans per second | 2,495 | **8,000** |
| USB half · mean time between scans | 715 µs | **125 µs** |
| Remote half · mean time between scans | 401 µs | **125 µs** |

Kyria I recorded **5.7× as many scans per second on the USB half** and **3.2× as many on the remote half**. The stock-derived diagnostic build ran rapid typing with USB on the right. Kyria I ran Melee with USB on the left and missed no scans in 16 seconds. The ratios compare scan rates across those two sessions.

### Input latency

In a [replay of the two firmware images](firmware/kyria-i/COMPARISON.md#matched-firmware-replay), the original waited **4.125–5.000 ms** after first detecting a clean press. A second key could restart that wait. Kyria I accepts the initial press on its first sample, then ignores bounce on that key for 5 ms. This can extend very short taps.

| Latency measurement | Original Vial Full | Kyria I |
|---|---|---|
| Added press debounce, replay mean | 4.56 ms | **0 ms** in Keyboard and Melee |
| Added release debounce after a 10 ms hold, replay mean | 4.56 ms | 5 ms in Keyboard, **0 ms** in Melee |
| Left press / release to Windows recorder | Unmeasured | **0.813 / 0.832 ms** |
| Right press / release to Windows recorder | Unmeasured | **1.324 / 1.169 ms** |

The [Windows measurements](firmware/kyria-i/COMPARISON.md#kyria-i-melee-with-usb-on-the-left) cover 20 taps per hand in Melee on the High performance power plan. Timing starts at the end of the scan that detected the input and ends when the recorder updates. Right-hand inputs traveled over the split cable. Left presses averaged **0.736 ms** excluding the first press. Stock had no equivalent recording, so the total latency improvement remains unmeasured.

## Putting it Together

[Kyria kit and PCB](https://splitkb.com/products/kyria-rev3) · [What goes into building a split keyboard?](https://docs.splitkb.com/product-guides/aurora-series/build-guide/what-is-what)

1. Soldering for the first time
2. 48 Gateron Ink V2 Black Silent Switches + PBT Caps & 2 tactile encoder switches + N/A Encoder knob (Yet to buy encoder knob... still deciding)
3. Learning a whole new KB Layout - [Cool KB Layout statistics](https://cyanophage.github.io/#handsdown-promethium)
4. I hand-soldered the backlight and underglow for the original build. Kyria I disables RGB lighting.
5. Two 128 × 64 OLEDs. The USB side shows layer and lock status in Keyboard or the game name in Melee. The other side keeps the logo.
6. Smaller pieces/screws/tinted glass/case + puck (puck for future tenting)/ect

## Benefits of Split KB - Why it might be worth changing layouts? WASD is inefficient in comparison to latest layout research

| Acronym           | Meaning                           | Impact on Typing                                                                                                                            | Impact Type | Example                                                     |
| ----------------- | --------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------- | ----------- | ----------------------------------------------------------- |
| **Alt-fingering** | **Alternate Finger Usage**        | Pressing a key with a different finger than traditional touch typing, optimizing finger movement.                                           | +           | Typing 'g' with index finger instead of middle finger.      |
| **Alternation**   | **Hand Alternation**              | Typing a key with the opposite hand from the last key pressed, balancing workload between hands and improving typing speed.                 | +           | Typing 'T' with right hand after typing 'H' with left hand. |
| **Roll**          | **Roll**                          | Typing two or more keys sequentially with the same hand, moving in the same "direction", which increases typing speed and is comfortable.   | +           | Typing 'sdf' with left hand fingers.                        |
| **Hand Balance**  | **Hand Balance**                  | Indicates the percentage split of typing workload between the left and right hands, preventing fatigue and improving typing efficiency.     | +           | 60% left hand, 40% right hand typing distribution.          |
| **Pinky off**     | **Pinky Finger Usage**            | Reducing strain on the weaker pinky finger by minimizing its usage during typing.                                                           | +           | Avoiding using the pinky for frequent key presses.          |
| **SFB**           | **Same Finger Bigram**            | Pressing two keys with the same finger in conjunction, which can lead to finger fatigue.                                                    | -           | Typing 'dd' with the same finger.                           |
| **dSFB**          | **Disjointed Same Finger Bigram** | Pressing two keys with the same finger, separated by x letters, disrupting typing flow and increasing errors.                               | -           | Typing 'r' and 't' with the index finger, separated by 'e'. |
| **SFS**           | **Same Finger Skipgram**          | Synonym for Disjointed Same Finger Bigram (dSFB), indicating two keys pressed with the same finger but separated by one or more other keys. | -           | Typing 'r' and 't' with the index finger, separated by 'e'. |
| **LSB**           | **Lateral Stretch Bigram**        | A bigram where the hand must stretch laterally, causing discomfort and slowing typing speed.                                                | -           | Typing 'v' after 'b' on a standard QWERTY keyboard layout.  |
| **Redirect**      | **Redirection**                   | A one-handed sequence of at least three letters that changes direction, disrupting typing flow and slowing speed.                           | -           | Typing 'sfd' on a keyboard layout.                          |


# Original Vial Full vs Kyria I

We started with **splitkb’s original Vial Full firmware** and optimized how it handles input on the Kyria rev3.1. Both halves run the modified build, **Kyria I**. We keep the original image for comparison and rollback.

| Firmware | Published file | Build output | SHA-256 prefix |
|---|---|---|---|
| **Kyria I · optimized Vial Full** | [`Kyria-rev3-ElitePi-I-BOTH.uf2`](README.md#downloads) | `candidate.uf2` | `8f64d24fa78b` |
| **Vial Full · splitkb stock** | [`Kyria-rev3-ElitePi-Stock.uf2`](README.md#restore-the-original-firmware) | `reference.uf2` | `c3636655a564` |

Both builds use [the same pinned source revisions](BUILD.md#inputs). The [build script](build.sh) first reproduces stock Vial Full and checks its [full SHA-256 hash](SHA256SUMS.txt). It then [applies this repository’s code](stage/integrate.py) to a disposable copy of that source and builds Kyria I. This keeps the upstream versions fixed while comparing the firmware changes.

## How much of the firmware changed?

**Most of the firmware still comes from the original software stack.** We kept splitkb’s Kyria configuration and Vial Full keymap as the starting point. Vial-QMK still handles typing, layers, macros, remapping and settings. The build also uses ChibiOS and the Pico SDK. Our changes focus on the path from a switch press to a USB report.

The modules added for Kyria I occupy **19,267 of the 78,620 bytes (24.5%)** in the firmware image. An exact authorship percentage is harder to establish because some changes compile alongside the original QMK code.

| Where the linked code and data came from | Bytes | Share |
|---|---:|---:|
| Kyria I modules for scanning, board integration, split communication, displays, controller input and timing | 19,267 | 24.5% |
| Upstream C files with project edits and the keymap object, including both original and modified code and data | 15,253 | 19.4% |
| Other upstream and build-generated objects, libraries and compiler support | 43,080 | 54.8% |
| Shared strings, linker stubs and alignment padding | 1,020 | 1.3% |
| **Total** | **78,620** | **100%** |

### Source files

- **Reused files.** Of the 206 C and assembly files compiled for Kyria I, 182 also appear in the stock build. Some contain edits. The stock build compiled 199 files, including 17 omitted from Kyria I.
- **Added modules.** The 24 additional C files include one generated game catalog. Excluding the generated catalog and its header leaves 23 C files and 20 headers with **2,476 lines** of nonblank, non-comment code. This count excludes tests, Windows software and build scripts.
- **Edits to existing files.** Across the 16 upstream C files we edited, **7,837 original lines remain unchanged**. The [integration scripts](stage/) add 154 lines and remove 31. The additions include 34 [generated checks](stage/schema.py) that protect the Vial settings layout. The build also changes the board configuration and clears nine default RGB bindings.

<details>
<summary>How to check the counts for these two UF2 files</summary>

Follow [the pinned build](BUILD.md#build-the-images-and-replay-the-test) and check both UF2 hashes. Compare the unique `Compiling` and `Assembling` paths in `reference.log` and `candidate.log`. Count C and header lines in `board`, `scan`, `split`, `display`, `gaming` and `metrics`, excluding `gaming/catalog.c` and `gaming/catalog.h`. For the upstream edits, compare the C files before and after [integration](stage/integrate.py) with `git diff --no-index --numstat`. The diff counts physical lines, including comments.

The byte counts use the linked sections in `candidate.map` and `candidate.elf` that supply flash contents for `candidate.uf2`. Sum `.boot2`, `.vectors`, `.text`, `.rodata` and the flash copy of `.data` once each. Exclude uninitialized RAM, UF2 packaging and trailing padding. Group `kyria_custom/` objects together, including the generated catalog. Group the 16 edited upstream objects with `quantum/keymap_introspection.o`. Count merged string storage once, separately from the contributing files. The original Vial Full image occupies 81,868 bytes by the same measure.

</details>

## What changed

| Area | Original splitkb Vial Full | Kyria I |
|---|---|---|
| Key scanning | Core 0 reads the switches in the same loop that services the split link and peripherals. | [Core 1 starts](board/startup.c) on each half. Its [scanner](scan/scanner.c) reads the local switches every 125 µs and queues changes for [Core 0](board/qmk.c). |
| Switch bounce | QMK’s global filter (`sym_defer_g`) waits for the matrix to settle. Another key can restart the wait. | [Each key has its own filter](scan/edges.c). A clean press registers on its first sample, followed by a 5 ms lockout on that key. Keyboard waits for a stable release. Melee accepts either edge immediately outside the lockout. |
| Split cable | QMK waits for a serial transaction in the foreground. | The [new protocol](split/link.c) queues changes, [checks packets](split/packet.c) and [acknowledges each update](split/reliable.c). It negotiates 921,600 baud at startup and falls back to 230,400 if the link drops. |
| OLEDs | Display transfers use blocking I²C writes. | [Queued I²C writes](display/i2c.c) send small blocks. The [USB-side OLED](display/screen.c) keeps the typing display and shows the game name in controller mode. |
| Lighting | Vial controls RGB lighting. | The build [disables RGB and clears nine default lighting bindings](stage/integrate.py) on layer 6. Saved lighting assignments stay in storage and do nothing when pressed. |
| Keyboard and gamepad | The stock image provides Vial typing layers and encoder mappings. | We kept those and enabled QMK’s [optional N-key rollover](stage/hooks.py) and [USB joystick support](stage/melee.py). The [Windows app](recorder/ModeForm.cs) switches modes without editing Vial. |
| Game profiles | No physical gamepad profile. | A [shared profile](profiles/master.json) defines the controls. The [Melee profile](profiles/games/melee.json) uses 24 switches, analog modifiers and horizontal reactivation. [Keyboard and Melee](README.md#switch-modes) run inside the same Kyria I image. |
| Diagnostics | The stock UF2 has no Kyria I timing recorder. The stock scan results below required a separate diagnostic build. | [Firmware counters](metrics/) and [Windows timing tools](timing/) separate scan, split, USB and host delays. [Measurement definitions](MEASUREMENTS.md) describe each timestamp. |

## Matched firmware replay

Kyria I accepts a clean press on its first sample. **Stock Vial Full waited 4.125–5.000 ms after that sample** in the ARM emulator. The hardware results below come from separate sessions. Without a matched stock measurement from switch contact to Windows, the total latency improvement remains unknown.

The [test](tests/stock_comparison.py) checks [both file hashes](SHA256SUMS.txt) and calls the stock `debounce` and Kyria I `qualify` routines. Both receive identical samples every 125 µs. Eight starting phases, spaced 125 µs apart, cover the stock millisecond timer. This equal sampling rate isolates the filters. It does not assume the stock board scans at 8 kHz.

| Sampled input | Original Vial Full | Kyria I Keyboard | Kyria I Melee |
|---|---|---|---|
| Press and hold 10 ms | Press after 4.125–5.000 ms | Press on first sample | Press on first sample |
| Release after that hold | Release after 4.125–5.000 ms | Release after 5 ms | Release on first up sample |
| Second key pressed 2 ms after the first | Both accepted together 6.125–7.000 ms after the first press | Accepted separately at 0 and 2 ms | Accepted separately at 0 and 2 ms |
| Contact bounces four times in the first millisecond | One press at 5.125–6.000 ms | One press at 0 ms | One press at 0 ms |
| Isolated 2 ms tap | Ignored | Press at 0 ms, release at 10 ms | Press at 0 ms, release at 5 ms |

The clean press averaged **4.5625 ms** of stock filtering over the eight phases. Zero means the filter accepted the sampled state immediately. Scanning, processing, transfer and Windows still take time. Eager presses can also register short noise pulses. The 5 ms lockout can extend a short tap or merge rapid changes on the same key.

## Typing and compatibility

- **128 keyboard report batches matched byte for byte.** The replay used temporary letter assignments in emulated memory to press and release 50 positions, then compared 28 batches with multiple keys, Ctrl and Shift. Each half was tested as the USB side. The report test starts from qualified rows and stops before USB hardware.
- The [binary audit](tests/verify.py) confirmed the same Vial ID, eight layers, encoder defaults, keyboard report and 34 storage and layout parameters. All default bindings matched apart from the nine RGB controls. The [build checks the Vial storage layout](stage/schema.py) before linking Kyria I.
- Both builds keep the 1 ms USB keyboard polling interval. The 8,000 Hz rate below describes local key scanning on each half. Kyria I adds a joystick and N-key rollover on the shared USB interface.

## On the keyboard

After installation, the [Windows recorder](recorder/Protocol.cs) verified the [Kyria I profile signature](gaming/catalog.h) on **both halves**. With USB on the left, all 448 Vial keymap slots matched the pre-flash backup. This check covered the saved layout at installation time.

### How the two cores are used

Each half has its own dual-core RP2040. The original Vial Full build ran keyboard work on **Core 0 only**. The [stock board configuration](https://github.com/vial-kb/vial-qmk/blob/dd43959ae5c08d8a28d38a1acf7b04e86b14a344/platforms/chibios/boards/QMK_PM2040/configs/mcuconf.h#L36) disables automatic Core 1 startup. The byte-identical stock rebuild had no separate scanner launch. Scanning shared a loop with split communication, lighting and display updates. During rapid input, the USB half spent an average of **459.50 µs of each 714.87 µs loop** in split communication. This accounts for 64.3% of elapsed loop time. The diagnostic did not measure CPU utilization or one-way cable latency.

Kyria I [starts Core 1 explicitly](board/startup.c) on both halves. The [scanner](scan/scanner.c) reads the local keys and queues accepted changes for [Core 0](board/qmk.c). Core 0 can service the split link and displays without scheduling each scan. Kyria I also changes debounce, split transport and display handling and disables lighting. These measurements cannot isolate the contribution of Core 1 alone.

### Scan rates and intervals

| Half and workload | Mean scans/s | Mean interval | Longest observed interval |
|---|---:|---:|---:|
| Stock diagnostic B · USB right, rapid typing | 1,399.1 | 714.87 µs | 21,271 µs |
| Stock diagnostic B · remote left, rapid typing | 2,494.8 | 400.86 µs | 50,654 µs |
| Kyria I · USB left, Melee | 8,000 | 125 µs | 125 µs |
| Kyria I · remote right, Melee | 8,000 | 125 µs | 125 µs |

The stock-derived diagnostic recorded 30 one-second windows per half. The table averages the window means and reports the largest interval recorded on each half. In the Kyria I run below, each half completed **128,000 scans in 16 seconds** with zero missed scans. The workloads, instrumentation and USB side differed. A long interval shows a gap between scans. It does not establish how long an individual key waited.

### Kyria I Melee with USB on the left

One Windows High performance session captured 20 taps per hand, 80 transitions. The left movement switch was local. The right attack switch crossed the split cable. The time estimate starts at the end of the detecting scan and ends when the foreground recorder updates its state. Physical switch travel, the wait for that scan, game processing and display time are outside the measurement.

| Input | Count | Split (µs) | Firmware to launch (µs) | USB completion (µs) | Windows delivery (µs) | App (µs) | Mean (ms) |
|---|---:|---:|---:|---:|---:|---:|---:|
| Left press, all | 20 | 0 | 96.8 | 506.7 | 145.6 | 63.6 | **0.813** |
| Left press, excluding the first | 19 | 0 | 90.3 | 495.6 | 147.1 | 2.6 | **0.736** |
| Left release | 20 | 0 | 91.7 | 600.1 | 136.8 | 3.0 | **0.832** |
| Right press | 20 | 412.9 | 128.8 | 644.4 | 134.7 | 3.2 | **1.324** |
| Right release | 20 | 338.0 | 126.7 | 571.7 | 129.7 | 3.0 | **1.169** |

The first left press took 2.278 ms, including 1.224 ms in the recorder. The second row shows the remaining 19 presses separately. The all-event mean was **1.034 ms**. Both halves returned to Keyboard and typing worked afterward. This session did not physically test every control, layer, OLED or encoder.

## Reproduce or extend the comparison

Follow [BUILD.md](BUILD.md) to rebuild the two images and run the replay. See [MEASUREMENTS.md](MEASUREMENTS.md) for timing boundaries.

For a physical A/B test, use **Keyboard** on both builds, identical Vial assignments and the same USB side, port, power plan and idle conditions. Use a common external trigger for switch contact and the same capture endpoint for both builds. Record presses and releases on each side and alternate the order of the builds. Without a contact reference, host timestamps alone cannot measure the initial scan and debounce delay.

# Original Vial Full vs Kyria I

Kyria I accepts a clean press on its first sample. **The original firmware waited 4.125–5.000 ms after that sample** in a controlled replay. A second key could extend the wait for the first one. Kyria I filters each key independently.

The test runs the original and updated UF2 code in an ARM emulator. The hardware results below come from a separate session. There is no matched stock measurement from switch contact to Windows, so these results cannot establish a total latency reduction or a speedup factor.

## Matched firmware replay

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
- The [binary audit](tests/verify.py) checked the same Vial ID, eight layers, encoder defaults, keyboard report and 34 storage and layout parameters. Nine stock lighting defaults were cleared. All other default bindings matched.
- The keyboard endpoint retains its 1 ms interval. Kyria I adds a joystick and NKRO on the shared interface. Stock cannot run the Melee test directly.

## On the keyboard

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

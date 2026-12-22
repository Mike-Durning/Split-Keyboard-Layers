# Kyria I architecture

This overlay targets only Splitkb Kyria rev3.1 with wired Elite-Pis. The public application entry points are QMK's matrix and post-init callbacks, keyboard and suspend tasks, and the existing vendor HID callback. See [BUILD.md](BUILD.md) for the pinned environment and [MEASUREMENTS.md](MEASUREMENTS.md) for the counter definitions.

## Stock comparison

[The offline comparison](COMPARISON.md) uses separate emulated memory for each UF2. The ARM harness supplies clock values and intercepts outgoing reports. The test owns sample traces and expected transitions. It drives the two debounce routines directly, then checks keyboard reports in a separate run starting with qualified rows. Neither path writes to a keyboard. Physical timing comes from the separate foreground recorder.

## Installed game definitions and activation

The versioned master owns role IDs, physical positions, logical outputs and default policies. Each game contributes only its identity, labels and sparse deltas. profiles/resolve.py checks both master and resolved values. profiles/generate.py produces read-only records in gaming/catalog.c and the corresponding Installed.cs. Both derive the same version signature. No runtime JSON, file, allocation or EEPROM access occurs during gameplay.

gaming/selection.c is the primary Core 0 transaction owner for operation 4. It validates game ID, options and idle state. split/link.c stages one offer, verifies the peer capability page and sends the existing 22-byte OPTIONS. A valid response to that ticket confirms the peer. A repeated host request rechecks input before selecting the table, publishing local options and committing. Pending work expires after 150 ms. Refusal, interruption, suspend and peer loss clear the offer and resynchronize authoritative options. An accepted neutral is required before leaving an active game. On a disconnected exit the next peer snapshot is quarantined in the link until each held switch releases.

gaming/controller.c owns the single active pointer and per-session controls. gaming/layout.h maps deltas to unique logical bits with a precomputed per-half permutation. Its projection reads only the resolved map, held controls and horizontal winner. The common USB path, startup, PIO and DMA implementation are independent of game identity. display/screen.c observes the committed selection on the primary and invalidates cached content on transitions. The host can select an installed ID. No board shortcut is assigned.

## Ownership and sequence

| Owner | Mutable data or peripherals | Public boundary |
|---|---|---|
| Board startup | Core 1 boot FIFO exchange, pause generation, volatile profile | board/contract.h |
| Scanner on Core 1 | Four row pads, seven column pads, debounce state, queue head and recovery snapshot | scan/scan.h |
| QMK adapter on Core 0 | Queue tail, two pending transitions, effective matrix and encoder delivery | matrix_init, matrix_scan, keyboard_post_init_user |
| Split service on Core 0 | Frame timing, acknowledgement state, last peer matrix, page request | split/link.h |
| PIO0 UART and interrupt | TX and RX machines, byte ring, transmit cursor, completion statistics | split/wire.h |
| GP1 handoff | One gate machine, three allocated DMA channels and the DMA timer sample | split/turn.h, private to the UART |
| OLED service on Core 0 | QMK rendering, queued block copies, I2C1 registers and retry timer | screen_service and screen_suspend |
| Diagnostics | Scanner owns one histogram bank, Core 0 owns returned slots, counters and 64 records | metrics/metrics.h |
| Direct keyboard adapter on primary | Explicit paired usages, bound sources and direct Ctrl | gaming/axis.h and gaming/adapter.c |
| Gaming Mode on primary | Horizontal priority, last desired snapshot, failed-send state and quarantine | gaming/controller.h |
| USB gamepad adapter | Nine-byte report serialization and ChibiOS queue submission | stage/melee.py |
| Session profile | Primary Core 0 publishes the volatile settings, each Core 1 snapshots its local policy | board/profile.h |
| Windows recorder | Device handle, request nonce, captured rows and CSV output | IPort and Protocol |

Each side uses its own microsecond clock. The adapter compares only times on the same controller. Local event time is the end of the qualifying read. A remote event receives a new timestamp on primary acceptance. The two streams remain ordered internally. Cross-hand order follows local availability and can differ from physical actuation order.

## Boot, power and flash

QMK's original split detection runs first. GP19 detects USB and GP9 selects the hand. The RP2040 ROM launch starts during matrix initialization so the scanner alone can supply Bootmagic. The launch masks interrupts on Core 0 during the 0, 0, 1, vector table, stack top and Thumb entry echo sequence. It restores the prior mask afterwards. A 25 ms failure goes back to USB boot. The QMK board keeps automatic secondary RTOS startup disabled.

Core 1 has a dedicated linker-reserved stack ending at 0x20041c00. It masks interrupts, disables SysTick and clears external enables and pending bits. It publishes a stable startup snapshot. Normal event publication starts only after QMK post-init. The stock reset key behavior remains available. USB suspend retains the nominal 17 ms wake check, servicing the asynchronous link and OLED-off queue in one millisecond steps.

Settings writes and erases first request a unique park generation. The scanner releases the rows before acknowledging, then spins entirely in SRAM. The writer fails closed if the matching acknowledgement takes over 5 ms. Core 0 disables interrupts across the stock XIP operation and signals release after flash is safe. A pause invalidates unfinished stability windows. Both software reset and bootloader paths stop the scanner. The early double-tap reset runs before launch. See [RP2040 flash guidance](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html#hardware_flash).

## Input

Every scan selects one row low, waits a nominal 2 µs, reads all seven active-low columns from one SIO word, then releases to input pull-up. Row pins are 4, 5, 6, 7 on the left and 27, 26, 22, 20 on the right. Column order is 8, 27, 26, 22, 20, 23, 21 on the left and 23, 4, 5, 6, 7, 8, 21 on the right. The valid mask covers 25 positions per half regardless of switch population.

TIMERAWL provides absolute 125 µs deadlines without taking a timer alarm from ChibiOS. Skip expired slots and record them. The default 20 µs release interval leaves roughly 37 µs for software after four nominal select and release waits. This is the nominal budget. At 30 µs those waits alone total 128 µs. This conservative control will skip slots. No overclock is used.

Each changed scan enqueues one full 32-bit state with time and sequence. Typing changes reach QMK in its original row and column order. Gameplay consumes a single qualified half-state before QMK processing. Distinct scans are never collapsed in normal delivery. Typing consumes one transition per matrix task. In Gaming Mode the foreground can consume one transition at each of three service points. It updates the QMK shadow after delivery. A busy USB queue pauses new dispatch while the scanner and split link continue. There are 128 slots per controller. Release and acquire operations publish slots and free them. A full queue retains unread slots, counts failed insertions and publishes a revision-protected current state. After drain, the reader repairs missing transitions from the newest state. An overflow can lose intermediate taps and disqualifies a run.

In typing mode, press qualification is eager, followed by a 5 ms per-key lockout. A release then needs 5 ms continuously open. The alternate mode defers both edges by 5 ms. The profile also supports independent eager or deferred down and up edges, plus eight symmetric per-position exceptions. A versioned snapshot prevents the scanner from blocking on the foreground writer. After an eager transition its own deadline suppresses bounce. At expiry the actual raw state is reconsidered. QMK retains tap-hold, combo, macro, layer and report handling. Existing lighting assignments are counted at startup and mapped to KC_NO only during execution. There are no automatic configuration rewrites.

## Split and display

The stock one-wire serial driver used two PIO0 machines and a foreground wait. This overlay replaces its protocol and owns the same GP1 line. The serial programs use 30 of 32 PIO0 instruction slots with the original inverted output-enable convention. Hardware restores receive mode at the final stop bit. The RX ring holds 128 bytes. The primary initiates each exchange, leaving 32 µs after receiving the other side. The short poll uses six bytes. An input frame uses eleven and a metrics response uses 33. A CRC-16, opposite-hand flag, poll tag and update sequence guard acceptance. The remote retains up to 64 updates until acknowledged. A repeated sequence is acknowledged without redispatch. Events take precedence over historical pages.

Before launch the receiver waits on internal PIO flag 6. After the final stop the transmitter leaves GP1 high impedance, signals flag 4 and parks. The gate pushes a single fixed mask into a private FIFO. A three-transfer DMA chain clears only the pad drive bits through the atomic alias, saves TIMERAWL in SRAM and signals flag 5. The gate then preloads a high value, enables the original weak 2 mA drive, releases RX with flag 6 and signals Core 0 with flag 1. The ISR can run late without resetting an active receiver. UART FIFOs remain eight words each.

The foreground arms the first transfer once per frame. The DMA channels use fixed endpoints, reload one word on trigger and request no completion interrupts. A transmitter timeout stops all three machines and cancels outstanding DMA. Recovery checks for retired writes before clearing internal tokens and rearming. A pending abort never spins in the input loop. With insufficient channels, startup retains the interrupt-driven path for typing and declines the H capability check.

Both line drivers start at 230,400 baud. After the first successful SETTINGS response, the primary alone requests the normal 921,600 setting (mode 64) once. The next SETTINGS exchange still runs at 230,400. The remote changes after transmitting the response and the primary changes after accepting it. On lost contact both enter recovery at 230,400 (speed bits cleared) and stay there until explicit selection or a new boot. Neither negotiation nor recovery writes EEPROM. The baseline framing and 1 ms USB endpoints stay unchanged. Detailed Gaming Mode adds an 11-byte timed change. Match the new session flags and vendor protocol version on both halves.

State changes and 16 ms refreshes carry the primary matrix, OLED power and session mode. Idle responses periodically include the full peer state. The link uses a 3.4 ms transaction budget, three prompt retries, then spaced probes. On 50 ms silence it releases the peer matrix, discards stale remote work and reverts to 230400 baud. Rates change after a settings exchange at the previous rate. Settings are volatile. The new protocol requires matching firmware on both halves.

The stock 128 × 64 renderer retains the 180° orientation, dirty bitmap, layer and lock names, remote logo and 50 ms refresh interval. It emits one 32-byte dirty block per pass through copied queued buffers. The I2C1 pump fills at most twelve bytes per pass and never waits for STOP. A 4 ms transfer deadline or bus error starts a 250 ms backoff followed by controller and display initialization. GP2 and GP3 use the existing 400 kHz configuration. The stock blocking I²C transmit path is unreferenced.

## Resource decisions

SIO handles the sparse matrix without a competing PIO owner. PIO1 remains available. The handoff claims three channels through the ChibiOS allocator. The scan path uses no DMA. The scanner uses fixed storage and SRAM-resident hot paths. Core 1 polls the hardware timer and remains active during slack. A low-power alarm wakeup, DMA and PIO scanning would each add ownership and timing questions. Defer them pending physical traces. Retain the pinned optimization settings and userspace LTO choice. Neither throughput nor electrical reliability can be established by linking an image.

## Optional direct input

Typing still uses QMK action_exec. Explicit direct keyboard pairs can bypass tap-hold and combo decisions on their selected keys. The adapter counts duplicates and remembers press ownership across layer changes. It projects both held directions into a temporary keyboard report. The keyboard path has no priority resolver enabled.

Gaming Mode owns all 50 switches. game_pass calls the physical resolver directly before QMK's row loop. The controller skips ordinary key handling and keeps the matrix shadow current for typing re-entry. QMK still services timers, encoders, the display and host requests. In typing mode gaming_batch and gaming_skip retain the preexisting optional keyboard overlay and held-exit handling. k_hand exposes the two current 32-bit switch snapshots to the foreground. layout.h is a pure transformation using the physical row and column masks. axis_next resolves only the two logical main X inputs. A same-batch tie starts neutral. Releasing the winner reactivates a held opposite immediately. Control trials map simultaneous horizontal holds to zero. Partial shields and modifiers are calculated before report comparison. No callback reads the typing map to select a controller action.

controller.c compares a complete eight-byte state, submits changes once and retries a failed submission from the next foreground pass. An unresolved post prevents the next dequeue. If an outage fills a bounded input queue, intermediate edges can still be lost and diagnostics flag the run. Return to typing requires an accepted neutral submission. The adapter masks the releases of already-held switches after exit. Suspend quarantines holds at resume and sends neutral. Link loss produces a remote release through the ordinary merge. State reconciliation can restore physical holds. Only a return from the controller to the exact default typing profile bypasses the all-up gate.

gaming/post.h reserves one complete output slot while the ChibiOS lock is held. The existing notification starts transmission when idle. The completion interrupt services queued buffers using the same driver. stage/melee.py enables QMK's existing shared joystick descriptor and report storage. It supplies the sole producer with report ID 7, six signed axes and twelve buttons. It leaves the generic periodic joystick and ADC paths disabled. The Windows tools use DA 4B 06. The normal Vial command format and EEPROM addresses do not change.

NKRO is a volatile profile opt-in, subject to host report protocol. Boot protocol retains the eight-byte keyboard report. The additional HID collection uses report ID 6 on the shared endpoint. The Vial definition, raw interface, saved maps and settings storage remain compatible. Disabled combo slots and trailing disabled overrides are skipped using bounds refreshed by Vial's own reloads. Original Vial entry indices do not change.

## Wire and measurements

The original settings packet retains its power bit. A separate CRC-protected OPTIONS request carries the 22-byte extension on change and after reconnection. A matching response acknowledges the sent generation. The existing timeout and base-rate fallback remain in force. The remote never drives the line unprompted.

The display planner caches the last render inputs, checks idle state at 50 ms intervals and drains in-flight work separately. A pending input can defer idle work by up to 2 ms beyond a deadline. The active controller window is published by pointer rotation. The spare record is cleared in 64-byte steps. Ordinary typing retains the original copy and clear sequence.

Each half retains 64 published records of 2,496 bytes. Each includes 84 counters and 30 packed distributions. The recorder skips empty trace pages using a bit mask. USB enqueue notification assigns a timestamp to a FIFO slot per endpoint, including placeholders for unrelated traffic. The completion callback publishes a finished sample and the foreground drains it. Queue reset counts lost timing correlations. See MEASUREMENTS.md for timestamp boundaries.

The Kyria I Windows tools use mode 64 for --defaults and mode 0 for --recovery. SplitForm owns the split countdown focus gate. ModeForm selects a session and owns the short matched tests. The typing escape uses the primary acknowledgment even when the peer is offline. TrialChecks reads named timing columns to distinguish local activity from remote changes and polling. Capture writes the rejection reason alongside a flagged file.

## Gaming Mode data flow

Only the physical controller flag enables this path. Core 1 publishes a complete qualified snapshot after the last row goes high impedance, then finishes the normal release interval before another selection. The 125 µs absolute scheduler, startup, flash park and typing filter stay intact. Gaming Mode starts with 5 ms eager lockouts in both directions.

On the primary the first foreground pass checks queued input before split maintenance, then takes newly received work if no earlier change was sent. The two additional passes follow quantum_task and encoder handling, ahead of display work. The peer moves local events into the outbox before polling. Each pass is bounded. No timer schedules a game action. A prior failed report must clear and pending input must drain before a profile exit can commit neutral. The neutral command can still be acknowledged by the primary if the peer is offline.

The normal controller path carries no detailed timing. During a timing session bit 31 of the mirrored settings word requests the shared request boundary. The peer measures from the qualifying scan to its poll reception. The primary measures from its DMA timestamp at the end of TX through response processing. split/anchor.h packs the signed offset into an eleven-byte TIMED change and reconstructs an elapsed-time estimate without comparing absolute clocks. The normal encoder packet and CRC, sequence and acknowledgment rules remain in place. See MEASUREMENTS.md for uncertainty.

metrics/usb.c tags queue posting, hardware arm and completion under ChibiOS serialization. Only the foreground drains samples and updates the recent ring. timing/Session.cs confirms a matched pair, opens one measurement gate and restores typing before reading the records. Operation 5 page 3 snapshots the hardware counters on either side of the timing gate. No data requests occur during tapping. timing/analyze.py is an offline reader. It never talks to the device.

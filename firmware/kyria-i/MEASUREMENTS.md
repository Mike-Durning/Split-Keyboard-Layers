# Kyria I measurements

Kyria I keeps DA 4B 06 operations 0–4 and the read-only operation 5. Use the matching recorder. Mode 64 is the normal 921,600 profile after negotiation. Mode 0 is the 230,400 recovery profile. Windows prepends a zero report ID. Operations 0 and 1 read a local or remote page. Operations 2 and 3 resolve the newest completed window. Operation 4 with ID 0x4B43 sets a volatile profile after validation. The original mode byte remains intact. The extension contains flags, down and up policies, two direction usages, one Ctrl position and eight position and policy pairs. The primary rejects changes while keys are held except for the explicit return from the controller to default typing.

Core 1 timestamps local scan starts at 1 µs resolution, including ordinary maxima, missed slots and separate flash gaps. Each one-second scan histogram uses single microsecond bins from 0 to 255, with 256 meaning at least 256. Use the unsaturated maximum for peaks. Core 0 intervals are separate. Scan work includes settling. Slack includes spinning.

The full 33-second countdown retains 30 complete windows per half. Short 11-second trials retain eight. Fetches start afterwards. The history has 64 windows. Pages 0 through 13 carry 84 unsigned counters. Each active trace uses three further pages in the order in metrics/latency.h. The D CSV has 640 columns. Blank means no timing samples. Per trace, N, Sum_us and Max_us precede 15 packed pairs of unsigned 16-bit histogram counts. Bin zero occupies the low half of the first word.

Inclusive latency bin upper limits in µs are 0, 1, 2, 4, 8, 12, 16, 24, 32, 48, 64, 96, 128, 160, 200, 250, 320, 400, 500, 625, 750, 875, 1000, 1250, 1500, 2000, 3000, 5000 and 10000. The last bin is unbounded above 10 ms. compare.py merges counts before taking nearest-rank percentile bounds. A sparse p99.9 can be only one observation. The exact peak and sample size matter. Reject overflowed traces.

| Trace | Scope |
|---|---|
| RawDown / RawUp | Last raw edge to accepted change per local switch, measured at the ends of row scans. A bounce resets the raw timestamp. |
| LocalTake / LocalPut / LocalDone | Local qualifying scan to local consumption, first successful synchronous USB send return, and transmission completion respectively. On the remote only Take exists. |
| RxTake / RxPut / RxDone | Primary processing of the last byte of a valid remote change through the same stages. Excludes remote processing and transit. |
| Process / Wait / QueueToDone | Consumption to first USB send entry, entry to output buffer posting, and posting to completion callback. Wait includes copying and queue pressure. |
| QmkWork / TimerWork / ComboWork / OverrideWork / DirectionWork | Individual action_exec, quantum_task, combo, override and direct batch execution. Intervals can overlap and include interrupts. |
| RoundTrip / EmptyRoundTrip / ChangeRoundTrip / OtherRoundTrip | Entire primary poll to response processing, ordinary empty exchanges, responses carrying a change, and other exchanges. |
| ParseLag / Turnaround | Last received byte timestamp to response handling on the primary, or last request byte to beginning the response on the peer. |

Down and Up are unidirectional change batches except for Raw, which is per accepted edge. Mixed batches are counted separately. One batch can change multiple keys. NoSync covers dispatches with no immediately observed keyboard or joystick submission, including suppressed and deferred actions. USB completion is a device callback. No physical actuation, host or display latency follows from it. Never subtract clocks across halves.

OptionsFlags uses bits 0–4 for detailed timing, direct keyboard directions, main X priority, NKRO and physical joystick selection. The matched detailed flags are 17 and 21. OptionsTag identifies settings for comparison. Its low bit denotes SSBM. No positions, usages or typed content are included in captures. Detail adds overhead. Match the instrumentation across trials. Inspect errors, drops, reconnections, repairs, flash, saturation, skipped windows, USB failures and .rejected markers before considering a result.

## Detailed controller timing

The configuration tool reads operation 5 page 0 on the primary and page 2 on the peer before entering Gaming Mode. Both require ID zero and must return the I catalog signature 0x4935e08a, capacity 256 and format 1. The remote signature uses a reserved query for page 127 and ID 0x4743. The normal history ends at page 103. Page 1 reads a primary event indexed by the low 16 bits of its sequence. The client also verifies all 32 bits in the response. The 24-byte status payload consists of six little-endian words for signature, latest sequence, available count, invalid count, capacity and format.

The event payload contains three 32-bit words followed by six 16-bit words, all little endian. Sequence numbers wrap. Times are in microseconds. No HID values, keys, absolute clocks or screen data enter event storage.

| Field | Meaning |
|---|---|
| Sequence | Order of drained controller completions in detailed sessions |
| Done | Primary origin to the device USB completion callback |
| Transit | Estimated remote qualification to primary processing, or zero locally |
| Take | Primary origin to foreground consumption |
| Prepare | Primary origin to USB timing arm, after processing |
| Post | Primary origin to queue notification |
| Launch | Primary origin to return of the hardware start call, including a preceding queued transfer |
| USBFrames | Elapsed frame numbers from launch to callback, modulo 1024 |
| Flags | Low two bits indicate press, release or mixed. Bit 2 indicates remote. Bit 3 marks invalid correlation, missing transit or an excessive interval. |

On the local side the primary origin is the detecting scan's end, after all four rows have been read and released. Like G and H, I publishes before waiting out the last release gap. D Melee used a later timestamp after that gap. The raw-to-accepted checks verify that clean edges needed no additional scans. For a remote update the primary origin is when the receiving foreground handles the response. A valid remote estimate adds Transit once to Done. Keep the original RxDone column for comparisons to the older partial path.

### Split timing

The primary sends a regular request. After the last byte, DMA samples the primary timer before PIO enables the receive bias. G sampled it inside the TX completion interrupt. The peer timestamps reception of that same byte. Each side measures an elapsed time with its own timer. The peer records its request reception minus the remote scan timestamp, which can be negative for an input accepted during turnaround. The primary adds the response processing time minus its request TX-end timestamp. This measures the wait for a poll as well as the reply path. It does not rely on dividing a round trip by two. The primary DMA read and peer receive interrupt observe slightly different instants. Sampling phase, interrupt latency, timer resolution and drift create uncalibrated error. Transit is an estimate.

The signed offset from −4,096 through 28,671 µs is biased by 4,096 and carried in seven unused matrix bits plus the encoder byte of a TIMED frame. Only ordinary switch changes without encoder data qualify. The packet remains eleven bytes. A retry recalculates the offset from the original scan. An invalid interval falls back to ordinary input or a flagged record. Old peers do not advertise H automatic handoff. The recorder refuses unmatched profiles.

### Hardware turnaround

Operation 5 with page 3 and ID zero returns six little-endian 32-bit aggregate values from the USB half. The I timing tool reads them before opening the foreground gate and after closing it. It writes handoffs.csv with both snapshots and their interval. The interval includes the brief quiet period before the final history read. Subtract wrapping counts only. BootPeak_us always retains the high water since startup.

| Field | Observation |
|---|---|
| Completed | Hardware turnarounds acknowledged by Core 0 |
| AtLeast32_us | Completion interrupt serviced at least 32 µs after the DMA sample |
| AtLeast64_us | Same delay at least 64 µs, included in the preceding count |
| BufferedReplies | RX FIFO already held data during the completion handler |
| BootPeak_us | Longest observed service delay since startup, including setup |
| TxAborts | Stuck transmitter resets, independent of the normal reply timeout count |

A delayed handler or buffered data shows work proceeding in hardware. Neither proves an old frame would have failed. The snapshot does not calibrate IRQ skew between halves. Look for errors, timeouts and retries in firmware.csv on **both** sides. An abort, changed profile or any original rejection flag disqualifies a timing run. The new timestamp can include time G missed while its interrupt was delayed. Compare receipt-to-action separately from the total remote estimate.

### Joining the streams

The foreground app uses controller Raw Input, the host USB completion trace and the Windows performance counter. It records the receipt of WM_INPUT and completion of a simple state update before drawing. The helper uses UCX transfer headers and an isolated 40-pair marker. No foreground polling of counters occurs during the gate. The app restores typing and then collects the event and per-second histories. Use analyze.py on the saved directory. It checks focus, matching, chronology, fault counters, options, scan consistency, firmware sums, hand and direction. It rejects incomplete or inconsistent samples. All raw data remain available for inspection.

The estimated action interval is Transit plus Done plus the measured host USB-to-action interval. The device callback and the host USB event have an unknown relative offset. Frame count is useful for detecting unusual waits. It does not identify individual USB IN tokens. The analyzer keeps all first presses in the main results and separately shows the effect of excluding the first controller event of each app session. P95, p99 and p99.9 use the nearest rank and can equal the maximum on short captures. Do not interpret these as stable population statistics.

## Installed game extension

The 22-byte options are unchanged. Operation 4 adds a little-endian installed ID in the final two previously reserved bytes, at zero-based offsets 30 and 31 of the 32-byte device report. The Windows buffer has one extra leading zero. ID zero keeps explicit diagnostic options and the existing typing escape. ID 1 selects Melee and requires the resolved options, with optional detail. Controller entry can return pending (0x40). Repeat the same request until acknowledged or refused. The Windows tool limits retries. The primary checks its automatic handoff and queries the peer signature before offering settings. It waits for the OPTIONS acknowledgment before local activation. An incomplete offer expires after 150 ms and the peer is resynchronized. A state change, refusal, loss or suspend can cancel the offer.

Operation 5 page 4 with ID zero reports the 32-bit catalog signature followed by the active 16-bit game ID, zero in Keyboard. The remaining bytes are reserved. The catalog signature identifies format I1 and its resolved definitions. It is a compatibility check. Use the release SHA256SUMS.txt to verify exact binaries.

The foreground app checks both orientations, prompts the USB hand first and validates the local and remote flag against the physical action. The offline analyzer reads the USB half from the recorded firmware windows. It accepts the normal instrumented Melee profile with 5/5 ms lockouts. The left-only short trial form has separate controls. Do not combine USB orientations in comparative results.

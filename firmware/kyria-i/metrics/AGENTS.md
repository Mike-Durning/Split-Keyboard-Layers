# Buffered timing

Inherits ../AGENTS.md. windows.c hands completed histograms from Core 1 to Core 0. records.c assembles the live window and history.c publishes it. hid.c serves version 6 reports and whitelisted nonpersistent profile changes through the existing Vial interface.

Never expose keys or text in the counters. A field change requires reviewing the page count, protocol version, recorder indices and CSV parser together. Exercise history wrap, malformed requests, remote polling and both recorder fixtures.

latency.h defines the trace order and upper bounds. usb.c tracks posted buffers under ChibiOS serialization and emits only completion timestamps to the foreground. Keep IRQ writers away from record_t. Preserve the firmware, decoder and compare.py contracts together.

The profile gate requests controller_leave before applying typing settings. Only the exact default typing exit can release held controller inputs. Keep the normal all-up requirement for every other change. Gamepad and keyboard submissions share the same timestamp boundary.

history.c owns all record pointers. A borrowed live counter reference expires at the next history commit. A game commit rotates a spare, and history_ready clears it in bounded slices before reuse. event.c owns the duration ring. Its only external transport is read-only operation 5. Keep the 24-byte little-endian layout aligned with timing/Timeline.cs and tests/events.py. USB frame deltas use the ten low bits exposed by the pinned driver.

Operation 5 page 3 snapshots aggregate primary-side hardware handoffs through split/link.h. Pages 0 and 2 advertise the generated catalog signature only when automatic handoff is available on the queried half. Preserve the event layout, original rejection counters and 640-column history.

hid.c decodes operation 4 including the optional game ID, then delegates to selection_request. Pass pending responses through as 0x40. Operation 5 page 4 reports local catalog and game ID. Do not write the layout to EEPROM.

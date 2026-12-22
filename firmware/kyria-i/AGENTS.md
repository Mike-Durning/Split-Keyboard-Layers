# Kyria I

Inherits [firmware guidance](../AGENTS.md). Follow [ARCHITECTURE.md](ARCHITECTURE.md). This is a keyboard-specific overlay with a pure input path, a Core 0 composition root and separate device adapters. Preserve the exact Vial Full target. Build only in a fresh disposable tree.

Keep downstream guidance scoped to its owner. Update the corresponding tests, metrics definitions and guide when changing a contract. Follow [BUILD.md](BUILD.md) for reproduction. Programming either board or erasing settings requires the owner's direction.

The dedicated profile owns a joystick on the shared IN endpoint. Use protocol 6 on both halves and in the recorder. Preserve the Vial schema, recovery negotiation and ordinary typing. Changes to the physical controls must agree across profiles/master.json, gaming/layout.h, tests/pad_fixture.py, Controls.html, Kyria-I.ini and MELEE.md.

Kyria I shares the split transport across Keyboard and the controller engine. Preserve the normal QMK path and the opt-in flags. The Windows tools read both generated catalog signatures before controller entry. Update tests/queue_image.py, tests/compatibility.py, tests/events.py and the timing documentation together when changing the USB or elapsed-time contracts.

Keep GP1 turnaround in split/turn.c and UART ownership in split/pio.c. Do not stretch the guard, loosen rejection criteria or hide retries. Use tests/turn_image.py for masked interrupts. Historical multi-image checks such as tests/reply_race.py require additional archived builds. Never treat simulation as qualification on the cable.

Profile authoring starts in profiles/master.json. Keep declarative games in profiles/games. This release installs only Melee. Keyboard is the power-up mode. Preserve software switching without a physical shortcut. Rebuild both halves and the tool set after any definition change. Run profiles/generate.py --check before building. See PROFILES.md.

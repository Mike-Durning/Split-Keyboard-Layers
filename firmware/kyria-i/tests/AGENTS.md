# Validation

Inherits ../AGENTS.md. Production C is compiled with simulated peripherals in test.sh. pair.py loads distinct virtual controllers. hardware.c provides the register file and synthetic time. Simulate.cs uses native fixture pages without a device. verify.py reads final UF2, symbols and disassembly.

stock_comparison.py runs both hashed UF2s via arm_harness.py. Keep raw filter input separate from qualified keyboard rows. Stock uses a millisecond timer, while Kyria I uses microseconds. Update COMPARISON.md if the trace set, phase grid or measurement boundaries change.

Keep fake inputs and accelerated time outside production. Never report synthetic values as measured keyboard performance. A simulation pass cannot qualify an electrical configuration or a physical key.

gaming.c uses the real resolver and report projection. analysis.py checks merged distributions and paired data against temporary fixtures. Run it after Simulate.cs. Distinguish empirical margins from simulated timing.

Cover delayed discovery, lost speed acknowledgements, fallback and explicit re-selection for either USB orientation in pair.py. Simulate.cs checks the CLI defaults and guided acceptance independently of Windows focus. An optional third verify.py argument compares the D 921600 binaries and schema.

arm_harness.py loads the candidate image into Unicorn with host I/O stubbed. pad_fixture.py supplies an independent physical oracle. melee_trace.py records deterministic synthetic instructions and report bytes only. controller_contract.py checks the standalone map and profile. Keep these simulated traces separate from real key-free captures.

paths.c covers the split offset encoding, buffer adapter and history rollover. compatibility.py checks both USB hands, blocked input and typing parity. queue_image.py invokes the pinned ChibiOS queue in emulated SRAM and stops at the USB hardware boundary. Its field offsets are specific to the tested build. events.py verifies timing joins and rejection behavior on synthetic inputs.

pio.py decodes the UART and handoff instructions. turn_image.py runs the linked driver with simulated registers and injected DMA state. reply_race.py compares the linked G and I interrupt and parser paths using modeled line readiness, including true byte loss. Test old binaries by hash. Report instruction counts, simulated schedules and hardware time separately.

profiles.py resolves mutations and writes a second game only to the native test directory. gaming.c runs both through one engine. pad_fixture.py explicitly selects the release ID in I. The ARM harness stubs the peer offer while pair.py tests that real exchange in two virtual boards. display.c drives the actual label service with synthetic QMK and I2C. Preserve the independent H report oracle.

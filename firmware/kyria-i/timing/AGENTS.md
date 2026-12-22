# Foreground timing

Inherits ../AGENTS.md and uses the public recorder protocol. Session.cs controls the volatile session, foreground gate and typing restoration. UsbClock.cs communicates only with the bounded header-only helper. HostEvents.cs retains elapsed ticks and hand and transition classes. Never store input payloads. Timeline.cs reads the 24-byte post-run event pages. analyze.py joins verified ordered streams and rejects incomplete data. Run timing/build.py with existing Fields.cs and tests/events.py without opening a device. A live benchmark is a separate interactive step.

Timeline.Snapshot reads the primary hardware counters outside the foreground gate. Save their wrapping deltas in handoffs.csv, preserving the since-boot high water as a peak. Keep prior rejection checks and verify recorded aborts even if the link recovered.

Session verifies USB orientation before capture and after restore. The prompt uses the USB hand first. The analyzer derives it from the stable firmware roles and verifies against independent host actions. Keep both the left and right fixtures. Use the matching generated recorder/Installed.cs.

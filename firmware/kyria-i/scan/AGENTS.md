# Matrix acquisition

Inherits ../AGENTS.md. Core 1 alone controls the eleven matrix pads. scanner.c owns row timing and the startup snapshot. edges.c owns the per-key filter and the SPSC contract. Core 1 writes head and latest, Core 0 advances tail. Preserve the empty-queue revision check.

Use unsigned timer differences, no dynamic allocation and no QMK calls. Check both GPIO tables and the unused position mask against rev3 keyboard.json. Run tests/domain.c and tests/hardware.c on any timing change.

An accepted eager edge owns its lockout. Deferred edges use a stability interval. Check independent policy changes, lockout expiry, raw-change time and filter history after flash parks. Raw latency histograms stay with the scanner's active window.

Only the game policy publishes inside the final row release interval. Keep the complete four-row snapshot, the absolute next deadline and the full release clearance. Exercise all 16 orientation, mode and settling cases in tests/hardware.c.

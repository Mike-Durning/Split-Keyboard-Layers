# Board composition

Inherits ../AGENTS.md. contract.h owns clocks, handoff types and session options. startup.c owns Core 1 launch and the pause generation. qmk.c presents rows, merges local acceptance with remote receipt and calls the public link and metrics interfaces. Only Core 0 calls QMK.

Keep ROM echoes away from ChibiOS FIFO interrupts. The parked loop and all of its literals must reside in SRAM. Recheck tests/domain.c, tests/pair.py and the actual disassembly with tests/verify.py after any startup, USB or flash change.

profile.c validates volatile settings, publishes the per-hand filter policy and exposes the current profile through profile.h. The primary requires all keys up except the exact neutralizing exit through gaming/selection.c. k_hand returns one physical half's current matrix to foreground consumers only. Keep the 22-byte extension independent of the legacy mode and OLED bit. Cross-check the recorder, the OPTIONS exchange and tests/gaming.c.

contract.h defines KYRIA_DEFAULT_MODE for normal operation. Leave the initial zero session intact for discovery. Only split/link.c requests the one-time transition to the preferred speed.

game_pass is the bounded foreground checkpoint for the dedicated controller. Only the first pass runs metrics_tick. Keep the previous matrix synchronized before the profile gate can run. A pending controller write must finish before another input is consumed. Check tests/compatibility.py and tests/queue_image.py.

game_accept passes both physical switch words in left/right order to the common controller. Cancel any staged offer on suspend. The keyboard scan path remains QMK-owned.

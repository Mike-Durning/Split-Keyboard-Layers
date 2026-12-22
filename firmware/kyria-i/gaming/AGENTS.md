# Direct keyboard and Gaming Mode

Inherits ../AGENTS.md. adapter.c routes a changed matrix to either physical controller handling or the optional keyboard overlay. axis.h defines pure horizontal transitions. layout.h projects logical controls into six components and twelve button bits. No QMK layers, typing usages or timer-driven actions may enter this calculation.

controller.c owns the foreground winner, cached output, retry flag and held-key quarantine. controller.h is its contract with the profile gate, adapter and USB producer. Keep all 26 spares silent. Exit only after the neutral report is accepted. Test both USB orientations, layer changes and held exits in tests/melee_trace.py and validate the switch diagram and profile through tests/controller_contract.py.

controller_ready gates new input while a report is pending. post.h is a ChibiOS-only adapter inside the staged USB translation unit. It owns no queue state beyond one locked reservation. Use the existing notify and completion callbacks. tests/paths.c checks starvation, partial slots and byte order. tests/queue_image.py exercises the deployed implementation.

selection.c is the only foreground application entry for mode changes. It owns validation, neutral gating, controller_select and the authoritative commit. The split service owns temporary peer offers. controller.c owns active, controls and the cached report. layout.h contains pure projection. Match the permutation and output IDs to profiles/generate.py and resolve.py. catalog.c and catalog.h are generated. Never add per-game branches or profile scans to controller_batch.

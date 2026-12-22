# OLED output

Inherits ../AGENTS.md. screen.c schedules the stock layout, optional timing page, sleep and recovery. bus.h specifies deadline handling. i2c.c owns I2C1 and all queued bytes. Commands and payloads must survive changes to the QMK buffers.

Respect the FIFO capacity on every path including suspend. Reinitialize the entire display after a bus fault. Check tests/hardware.c and tests/pair.py, then check the two real displays and sleep behavior separately.

plan.h defines the content cache and service deadline. Never suppress bus draining for a dirty redraw or busy input. Invalidate cached content on mode changes and hardware reinitialization. Layer and lock changes are evaluated at refresh time.

The USB OLED reads controller_current only when the controller is committed. The peer keeps its stock logo. Invalidate the label on selection changes, exit or recovery. Run tests/display.c through test.sh.

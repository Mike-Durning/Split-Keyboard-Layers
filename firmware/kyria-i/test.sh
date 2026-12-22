#!/bin/bash
set -euo pipefail
exec > >(tee /out/native-tests.log) 2>&1
cd /job
cflags=(-std=c11 -O2 -Wall -Wextra -Werror -DKYRIA_SIM -I. -Itests)
core=(board/profile.c metrics/latency.c metrics/usb.c metrics/event.c scan/edges.c metrics/windows.c metrics/records.c metrics/history.c board/startup.c split/reliable.c)
gcc "${cflags[@]}" -pthread "${core[@]}" tests/domain.c -o /tmp/domain
timeout 15 /tmp/domain
gcc "${cflags[@]}" tests/paths.c metrics/history.c -o /tmp/paths
timeout 10 /tmp/paths
gcc "${cflags[@]}" '-DQMK_KEYBOARD_H="tests/key.h"' tests/display.c gaming/catalog.c -o /tmp/display
timeout 10 /tmp/display
gcc "${cflags[@]}" '-DQMK_KEYBOARD_H="tests/key.h"' "${core[@]}" gaming/adapter.c gaming/controller.c gaming/catalog.c tests/gaming.c -o /tmp/gaming
timeout 10 /tmp/gaming
python3 -B tests/profiles.py /tmp/trial
gcc -I/tmp/trial "${cflags[@]}" '-DQMK_KEYBOARD_H="tests/key.h"' "${core[@]}" gaming/adapter.c gaming/controller.c /tmp/trial/gaming/catalog.c tests/gaming.c -o /tmp/games
timeout 10 /tmp/games
mkdir -p /tmp/port/hardware/structs
touch /tmp/port/{hal,gpio,chibios_config}.h /tmp/port/hardware/{gpio,resets,clocks,structs/i2c,structs/sio}.h
gcc "${cflags[@]}" -I/tmp/port tests/hardware.c board/profile.c metrics/latency.c scan/edges.c metrics/windows.c -o /tmp/hardware
for hand in 0 1; do
    for mode in 0 1 2 3; do
        timeout 5 /tmp/hardware "$hand" "$mode"
        timeout 5 /tmp/hardware "$hand" "$mode" game
    done
done
echo "Mock I2C1 register pump: bounded fill, data snapshot, STOP, abort, saturation, deadline and reset passed"
gcc "${cflags[@]}" -fPIC -shared '-DQMK_KEYBOARD_H="tests/key.h"' "${core[@]}" \
    split/link.c split/packet.c split/pages.c gaming/catalog.c gaming/selection.c metrics/hid.c board/qmk.c tests/half.c -o /tmp/primary.so
cp /tmp/primary.so /tmp/remote.so
python3 tests/pair.py 0
python3 tests/pair.py 1
python3 tests/pair.py 0 lost-ack
python3 tests/pair.py 1 lost-ack
python3 tests/pio.py

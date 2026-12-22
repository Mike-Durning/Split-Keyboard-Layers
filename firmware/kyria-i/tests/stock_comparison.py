"""Replay the same inputs on the two linked UF2 images without opening any device."""
from pathlib import Path
from statistics import mean
import sys

from arm_harness import Machine, SCRATCH
from pad_fixture import Fixture, SWITCHES

STOCK = 'c3636655a564e50ab711679af52137bd4f96e5f7967f5f36b609c8689b1f9a63'
I = '8f64d24fa78b81b83106009810106f43ec4c93b0683eca58d8fc9651851bd212'
STEP = 125  # Synthetic sample grid in microseconds for both policies.
PHASES = range(0, 1000, STEP)
A, B = 1 << 12, 1 << 10
TRACES = {
    'clean': {0: A, 10000: 0},
    'overlap': {0: A, 2000: A | B, 12000: B, 14000: 0},
    'bounce': {0: A, 250: 0, 500: A, 750: 0, 1000: A, 10000: 0},
    'short': {0: A, 2000: 0},
}


def stock_edge(m, bits, previous, now):
    m.ms = now // 1000
    m.u.mem_write(SCRATCH, bits.to_bytes(4, 'little'))
    m.call('debounce', SCRATCH, SCRATCH + 8, 4, int(bits != previous))
    return int.from_bytes(m.u.mem_read(SCRATCH + 8, 4), 'little')


def i_edge(m, bits, previous, now):
    return m.call('qualify', m.sym['filter'], bits, now, 0)


def replay(folder, kind):
    stock = kind == 'stock'
    if stock:
        m = Machine(folder, stock=True)
        m.call('debounce_init', 4)
        m.u.mem_write(SCRATCH + 8, bytes(4))
    else:
        m = Fixture(folder)
        assert not m.call('mode_get') & 4  # DEFER_PRESS is clear.
        if kind == 'melee':
            m.mode(21)
            # policy follows cooked, hold, waiting, since[32], raw, raw_since[32].
            assert m.call('policy_read', m.sym['filter'] + 272, m.sym['policy_version'])
    assert m.digest == (STOCK if stock else I)
    edge = stock_edge if stock else i_edge
    base = 200000
    result = {}
    for name, trace in TRACES.items():
        for phase in PHASES:
            raw = cooked = 0
            events = []
            for t in range(0, 25001, STEP):
                old, raw = raw, trace.get(t, raw)
                new = edge(m, raw, old, base + phase + t)
                if new != cooked:
                    events.append((t, new))
                    cooked = new
            assert not raw and not cooked
            result[name, phase] = events
            base += 30000
    return result


def filters(folder):
    stock, keyboard, melee = [replay(folder, k) for k in ('stock', 'keyboard', 'melee')]
    for p in PHASES:
        d = 5000 - p
        assert stock['clean', p] == [(d, A), (10000 + d, 0)]
        assert stock['overlap', p] == [(2000 + d, A | B), (14000 + d, 0)]
        assert stock['bounce', p] == [(1000 + d, A), (10000 + d, 0)]
        assert stock['short', p] == []
        for path, release in [(keyboard, 5000), (melee, 0)]:
            clean = [(0, A), (10000 + release, 0)]
            assert path['clean', p] == path['bounce', p] == clean
            assert path['overlap', p] == [(0, A), (2000, A | B),
                                          (12000 + release, B), (14000 + release, 0)]
            assert path['short', p] == [(0, A), (5000 + release, 0)]
    print('Simulated time in microseconds from first sample, eight timer phases')
    for kind, data in [('Stock', stock), ('Keyboard', keyboard), ('Melee', melee)]:
        for name in TRACES:
            times = [data[name, p][0][0] for p in PHASES if data[name, p]]
            first = f'first down {min(times)}..{max(times)}, mean {mean(times):g}' if times else 'no edge'
            print(kind, name, first, 'phase 0 (time, mask)', data[name, 0])


def reports(folder):
    count = 0
    for left in (True, False):
        stock, updated = Machine(folder, left, stock=True), Machine(folder, left)
        assert (stock.digest, updated.digest) == (STOCK, I)

        def compare(bits):
            stock.ms += 12
            stock.put('matrix', (bits << (0 if left else 32)).to_bytes(8, 'little'))
            stock.reset_counts()
            stock.call('keyboard_task')
            before = [r[2] for r in stock.reports]
            after = updated.change(bits)
            assert before == after and before and all(len(r) == 8 for r in before)
            return before[-1]

        # Temporarily assign single-letter usages in emulated RAM only.
        for r, c in SWITCHES:
            if (r < 4) != left:
                continue
            usage = 4 + ((r % 4) * 7 + c) % 26
            for m in stock, updated:
                m.set_key(r, c, usage)
            assert compare(1 << (8 * (r % 4) + c)) == bytes([0, 0, usage]) + bytes(5)
            assert compare(0) == bytes(8)
            count += 2
        for m in stock, updated:
            for c, key in enumerate((4, 5, 6, 0xe0, 0xe1), 1):
                m.set_key(1 if left else 5, c, key)
        for bits in (2, 6, 14, 12, 8, 0, 16, 18, 16, 0, 32, 34, 32, 0):
            compare(bits << 8)
            count += 1
    assert count == 128
    print('128 matching keyboard batches across 50 switch positions and two USB orientations')


if __name__ == '__main__':
    if not __debug__:
        raise SystemExit('Use Python without -O to enable the checks.')
    folder = Path(sys.argv[1])
    filters(folder)
    reports(folder)

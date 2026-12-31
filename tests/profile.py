#!/usr/bin/env python3
"""Measure native 8bpp edit work and retain original active-screen frames."""
import argparse
import os
import re
from pathlib import Path
import tempfile

from native_session import NativeSession
from tf_fixture import seed

ROOT = Path(__file__).resolve().parents[1]


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument('evidence', type=Path)
    args = cli.parse_args()
    out = args.evidence.resolve()
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='zfe-profile-') as directory:
        tmp = Path(directory)
        tf = tmp/'tf.img'
        seed(Path(os.environ['ZEAL_TF_BASE']), tf, {'zfe.bin': (ROOT/'bin/zfe.bin').read_bytes()})
        with NativeSession(ROOT, out, Path(os.environ['ZEAL_OS_ROM']), tf) as app:
            app.boot('T:/ZFE.BIN')
            def frame(name):
                app.do(f'frame 1000000 {name}.ppm')
                app.ready()
                return (out/f'{name}.ppm').read_bytes().split(b'\n', 3)[3]

            def damage(before, after, *rects):
                changed = [divmod(i//3, 320) for i in range(0, len(before), 3)
                           if before[i:i+3] != after[i:i+3]]
                assert changed
                assert all(any(x <= col < x+w and y+20 <= row < y+h+20
                               for x,y,w,h in rects) for row,col in changed)

            launch = frame('launch')
            app.key('UP', '_startup_choice', 3, 0)
            app.key('UP', '_startup_choice', 2, 3)
            app.key('ENTER', '_mode', 7, 0)
            app.key('ESC', '_mode', 0, 7)
            app.key('UP', '_startup_choice', 1, 2)
            app.key('UP', '_startup_choice', 0, 1)
            app.key('DOWN', '_startup_choice', 1, 0)
            damage(launch, frame('launch-game'), (44,56,232,27))
            app.key('ENTER', '_mode', 8, 0)
            app.key('8', '_bits', 8, 1)
            app.key('ENTER', '_mode', 1, 8)
            app.do('frame 1000000 arcade-8.ppm')
            app.ready()
            # Place the guard after the linked data, below the high stack.
            symbols = (ROOT/'bin/zfe.map').read_text()
            heap = int(re.search(r'^\s*([0-9a-fA-F]+)\s+s__HEAP\b', symbols, re.M)[1], 16)
            guard = max(0xf000, (heap + 255) & ~255)
            marker = ' 0xa5' * 256
            addrs = range(guard, 0xfc00, 256)
            assert addrs, (hex(heap), "no room for the stack guard")
            print(f"Stack guard at {guard:#06x}, {len(addrs) * 256} bytes")
            for addr in addrs:
                app.do(f'wb {addr:#x}'+marker)

            def measure(key, symbol, expected):
                def value():
                    if symbol == 'dropdown-row':
                        return app.do('rb _dropdown 2')['bytes'][1]
                    return app.byte(symbol)

                before = value()
                assert before != expected
                for attempt in range(4):
                    app.do(f'run {650000 + attempt * 97331}')
                    app.do(f'press {key}')
                    start = app.do('until _dispatch_key 1500000')['tstates']
                    end = app.ready(100_000_000)['tstates']
                    got = value()
                    app.do(f'release {key}')
                    app.do('run 650000')
                    app.ready()
                    if got == expected:
                        return end - start
                    assert got == before and value() == before, (key, got, expected)
                    app.retries += 1
                raise AssertionError((key, symbol, expected))

            for key, symbol, expected in (('RIGHT', '_cx', 1), ('LEFT', '_cx', 0), ('SPACE', '_pixels', 1)):
                print(f'{key}: {measure(key, symbol, expected):,} T-states, dispatch → next poll')
            baseline = frame('edited')
            for key, symbol, expected, name in (
                ('F10', '_mode', 5, 'file-menu'),
                ('DOWN', 'dropdown-row', 1, 'file-menu-move'),
                ('RIGHT', '_dropdown', 1, 'edit-menu'),
                ('RIGHT', '_dropdown', 2, 'glyph-menu'),
                ('RIGHT', '_dropdown', 3, 'palette-menu'),
                ('RIGHT', '_dropdown', 4, 'view-menu'),
                ('ESC', '_mode', 1, 'menu-closed'),
            ):
                print(f'{name}: {measure(key, symbol, expected):,} T-states, dispatch → next poll')
                result = frame(name)
                if name == 'file-menu': first = result
                if name == 'file-menu-move': damage(first, result, (27,12,120,24))
                if name == 'edit-menu': damage(baseline, result, (69,0,28,11), (69,12,120,48))
                if name == 'menu-closed': assert result == baseline
            print('PASS: startup and menu highlight damage bounded; all five dropdowns restore exact canvas')
            app.key('F1', '_mode', 6, 1)
            print(f"help close: {measure('ESC', '_mode', 1):,} T-states, dispatch → next poll")
            assert frame('help-closed') == baseline
            print(f"glyph A → 255: {measure('END', '_glyph', 255):,} T-states, dispatch → next poll")
            assert app.byte('_glyph') == 255
            blank = frame('last-glyph')
            damage(baseline, blank, (8,28,144,144), (174,35,84,7), (174,64,16,16), (240,64,16,16))
            app.key('HOME', '_glyph', 0, 255)
            app.key('PAGE_DOWN', '_glyph', 1, 0)
            print(f"next glyph: {measure('PAGE_DOWN', '_glyph', 2):,} T-states, dispatch → next poll")
            assert app.byte('_glyph') == 2
            app.key('F3', '_mode', 2, 1)
            app.do('expect mem _mode 2')
            app.do('frame 1000000 arcade-browser.ppm')
            app.ready()
            app.key('ESC', '_mode', 1, 2)
            app.key('F5', '_mode', 3, 1)
            app.do('frame 1000000 arcade-exact.ppm')
            app.ready()
            app.key('ESC', '_mode', 1, 3)
            for key, steps in (('RIGHT', range(1, 6)), ('LEFT', range(4, -1, -1))):
                for step in steps:
                    app.key(key, '_cx', step)
            print('PASS: five cursor steps in each direction after closing modal views')
            app.ready()  # Stop outside the temporary page-3 mapping.
            for addr in addrs:
                app.do(f'expect mem {addr:#x}'+marker)
            print(f'Scripted keyboard retries: {app.retries}')
            print('PASS: stack guard unchanged through cursor, paint, browser and exact view')


if __name__ == '__main__':
    main()

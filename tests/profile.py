#!/usr/bin/env python3
"""Measure native 8bpp edit work and retain original active-screen frames."""
import argparse
import os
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
    with tempfile.TemporaryDirectory(prefix='zfont-profile-') as directory:
        tmp = Path(directory)
        tf = tmp/'tf.img'
        seed(Path(os.environ['ZEAL_TF_BASE']), tf, {'zfont.bin': (ROOT/'bin/zfont.bin').read_bytes()})
        with NativeSession(ROOT, out, Path(os.environ['ZEAL_OS_ROM']), tf) as app:
            app.boot('T:/ZFONT.BIN')
            app.key('2', '_mode', 8, 0)
            app.key('8', '_bits', 8, 1)
            app.key('ENTER', '_mode', 1, 8)
            app.do('frame 1000000 arcade-8.ppm')
            app.ready()
            # With the app's mappings visible, check a 2 KiB canary band
            # below the high stack after the expensive paths in this script.
            marker = ' 0xa5' * 256
            addrs = range(0xf000, 0xf800, 256)
            for addr in addrs:
                app.do(f'wb {addr:#x}'+marker)

            def measure(key):
                app.do('run 650000')
                app.do(f'press {key}')
                start = app.do('until _dispatch_key 1500000')['tstates']
                end = app.ready(100_000_000)['tstates']
                app.do(f'release {key}')
                app.do('run 650000')
                app.ready()
                return end - start

            for key in ('RIGHT', 'LEFT', 'SPACE', 'F3'):
                print(f'{key}: {measure(key):,} T-states, dispatch → next poll')
            app.do('expect mem _mode 2')
            app.do('frame 1000000 arcade-browser.ppm')
            app.ready()
            app.key('ESC', '_mode', 1, 2)
            app.key('F5', '_mode', 3, 1)
            app.do('frame 1000000 arcade-exact.ppm')
            app.ready()
            app.key('ESC', '_mode', 1, 3)
            # Explicit repeated make/break pairs at 60 ms cadence (10 MHz).
            for key in ('RIGHT', 'LEFT'):
                for _ in range(5):
                    app.do(f'press {key}')
                    app.do('run 300000')
                    app.do(f'release {key}')
                    app.do('run 300000')
                app.do(f'expect mem _cx {5 if key == "RIGHT" else 0}')
            print('PASS: ten directional inputs at 60 ms spacing, no retries')
            app.ready()  # Stop outside the temporary page-3 mapping.
            for addr in addrs:
                app.do(f'expect mem {addr:#x}'+marker)
            print('PASS: 2 KiB stack guard unchanged through cursor, paint, browser and exact view')


if __name__ == '__main__':
    main()

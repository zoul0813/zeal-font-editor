#!/usr/bin/env python3
"""Exercise F12 on a new private TF image using the actual editor keyboard."""
import os
from pathlib import Path
import subprocess
import tempfile

from native_session import NativeSession
from tf_read import extract

ROOT = Path(__file__).resolve().parents[1]


def main():
    with tempfile.TemporaryDirectory(prefix='zfont-text-') as directory:
        tmp = Path(directory)
        tf = tmp / 'tf.img'
        tf.write_bytes(Path(os.environ['ZEAL_TF_BASE']).read_bytes())
        subprocess.run(['zeal-stage', ROOT/'bin/zfont.bin', tmp/'rom.img'], check=True)
        with NativeSession(ROOT, tmp, tmp/'rom.img', tf) as app:
            app.boot()
            app.key('1', '_mode', 1, 0)
            app.do('expect mem _glyph 65 0')
            app.do('expect mem _pixels 0')
            app.key('F2', '_mode', 7, 1)
            app.key('ENTER', '_mode', 1, 7)
            app.key('SPACE', '_pixels', 1, 0)
            app.key('U', '_pixels', 0, 1)
            app.key('R', '_pixels', 1, 0)
            app.key('A', '_mode', 7, 1)
            app.key('ENTER', '_mode', 1, 7)
            app.key('O', '_mode', 10, 1)
            app.key('ESC', '_mode', 1, 10)
            app.do('expect mem _pixels 1')
            app.key('O', '_mode', 10, 1)
            app.key('Y', '_mode', 7, 10)
            app.key('ENTER', '_mode', 1, 7)
            app.do('expect mem _pixels 0')
            print(f'Scripted keyboard retries: {app.retries}')
        image = tf.read_bytes()
        original = extract(image, 'font000.f12')
        edited = extract(image, 'font001.f12')
        assert len(original) == len(edited) == 3072
        assert [(i, a, b) for i, (a, b) in enumerate(zip(original, edited)) if a != b] == [(65 * 12, 0, 128)]
    print('PASS: live F12 edit, undo/redo, save, save copy, and reopen; only byte 780 changed (00→80)')


if __name__ == '__main__':
    main()

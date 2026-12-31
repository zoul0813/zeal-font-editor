#!/usr/bin/env python3
"""Boot and exercise the ZIP's executable from a clean private TF image."""
import argparse
from hashlib import sha256
import os
from pathlib import Path
import tempfile
import zipfile

from native_session import NativeSession
from tf_fixture import seed
from tf_read import extract

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('zip', type=Path)
    args = parser.parse_args()
    rom = Path(os.environ['ZEAL_OS_ROM'])
    with zipfile.ZipFile(args.zip) as archive:
        assert sorted(archive.namelist()) == ['LICENSE','arcade16.txt','arcade16.ztp','arcade16.zts','zfe-guide.txt','zfe.bin']
        assert archive.testzip() is None
        members = {name: archive.read(name) for name in archive.namelist()}
    assert members['LICENSE'] == (ROOT/'LICENSE').read_bytes()
    assert sha256(members['zfe.bin']).digest() == sha256((ROOT/'bin/zfe.bin').read_bytes()).digest()
    with tempfile.TemporaryDirectory(prefix='zfe-package-') as directory:
        tmp = Path(directory)
        tf = tmp/'tf.img'
        seed(Path(os.environ['ZEAL_TF_BASE']), tf, members)
        with NativeSession(ROOT, tmp, rom, tf) as app:
            app.boot('T:/ZFE.BIN')
            app.key('ENTER', '_mode', 1, 0)
            app.key('SPACE', '_pixels', 1, 0)
            app.key('F2', '_mode', 7, 1)
            app.key('ENTER', '_mode', 1, 7)
            app.do('tap Q')
            app.do('run 30000000')
            shell = app.do('frame 1000000')
            assert (shell['width'], shell['height']) == (640, 480)
        result = tf.read_bytes()
        for name, expected in members.items():
            assert extract(result, name) == expected
        assert extract(result, 'font000.f12')[780] == 128
    print(f'PASS: TF-root ZIP boot/edit/save/shell return; {args.zip.stat().st_size} bytes; SHA-256 {sha256(args.zip.read_bytes()).hexdigest()}')


if __name__ == '__main__':
    main()

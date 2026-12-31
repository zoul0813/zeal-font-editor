#!/usr/bin/env python3
"""Build a deterministic ZealFS-compatible TF-root ZIP from bin/zfe.bin."""
import argparse
from pathlib import Path
import zipfile

from starter import read_glyphs

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    glyphs = read_glyphs(ROOT/'assets/arcade16.txt')
    files = {
        'LICENSE': (ROOT/'LICENSE').read_bytes(),
        'zfe.bin': (ROOT/'bin/zfe.bin').read_bytes(),
        'zfe-guide.txt': (ROOT/'docs/tf-guide.txt').read_bytes(),
    }
    for name, expected in {
        'arcade16.txt': (ROOT/'assets/arcade16.txt').read_bytes(),
        'arcade16.zts': b''.join(glyphs.get(i, bytes(32)) for i in range(256)),
        'arcade16.ztp': bytes.fromhex('0000 dfff'),
    }.items():
        sample = (ROOT/'examples'/name).read_bytes()
        if sample != expected:
            raise ValueError(f'outdated Arcade 16 example: {name}')
        files[name] = sample
    with zipfile.ZipFile(args.output, 'x', compression=zipfile.ZIP_DEFLATED) as archive:
        for name, data in sorted(files.items()):
            info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            info.external_attr = 0o100644 << 16
            archive.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)


if __name__ == '__main__':
    main()

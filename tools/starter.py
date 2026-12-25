#!/usr/bin/env python3
"""Compile the editable Zeal Arcade 16×16 design to an embedded C table."""
import argparse
from pathlib import Path

BASE = Path(__file__).resolve().parents[1]


def read_glyphs(path):
    glyphs = {}
    for line in path.read_text().splitlines():
        if not line or line.startswith('# '):
            continue
        if line.startswith('@'):
            slot = int(line[1:], 16)
            if slot in glyphs:
                raise ValueError(f'duplicate slot {slot:02x}')
            glyphs[slot] = bytearray()
        else:
            if len(line) != 16 or set(line) - {'.', '#'}:
                raise ValueError(f'invalid row in slot {slot:02x}')
            glyphs[slot].extend(int(''.join('1' if c == '#' else '0' for c in line), 2).to_bytes(2, 'big'))
    if set(glyphs) != set(range(32, 127)) or any(len(g) != 32 for g in glyphs.values()):
        raise ValueError('expected one 16×16 glyph per printable ASCII slot')
    if any(glyphs[32]) or any(not any(glyphs[i]) for i in range(33, 127)):
        raise ValueError('space must be blank; the other printable slots must be drawn')
    return glyphs


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument('--check', action='store_true')
    cli.add_argument('--samples', type=Path, help='write full 256-slot 1bpp ZTS and RGB565 ZTP here')
    args = cli.parse_args()
    glyphs = read_glyphs(BASE / 'assets' / 'arcade16.txt')
    lines = ['/* Generated from assets/arcade16.txt by tools/starter.py. */',
             'static const uint8_t arcade_1bpp[95][32] = {']
    for slot, data in sorted(glyphs.items()):
        lines.append('    {' + ','.join(f'0x{n:02x}' for n in data) + f'}}, /* 0x{slot:02x} */')
    lines.append('};')
    out = BASE / 'src' / 'arcade16.inc'
    text = '\n'.join(lines) + '\n'
    if args.check:
        if out.read_text() != text:
            cli.error('embedded C table does not match editable source')
    else:
        out.write_text(text)
    if args.samples:
        args.samples.mkdir(parents=True, exist_ok=True)
        (args.samples / 'arcade16.zts').write_bytes(b''.join(glyphs.get(i, bytes(32)) for i in range(256)))
        (args.samples / 'arcade16.ztp').write_bytes(bytes.fromhex('0000 dfff'))


if __name__ == '__main__':
    main()

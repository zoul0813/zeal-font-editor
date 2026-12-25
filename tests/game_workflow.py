#!/usr/bin/env python3
"""Create and reopen all four raw ZTS depths on isolated TF media."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from native_session import NativeSession
from tf_read import extract
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]


def sdk_match(tmp, depth, zts, ztp, ink):
    sdk = Path(os.environ.get('ZFONT_ZVB_SDK', '/research/Zeal-VideoBoard-SDK'))
    sys.path.insert(0, str(ROOT/'tools'))
    from starter import read_glyphs
    glyphs = read_glyphs(ROOT/'assets/arcade16.txt')
    target = Image.new('P', (256, 256))
    for slot, packed in glyphs.items():
        pixels = [(byte >> bit) & 1 for byte in packed for bit in range(7, -1, -1)]
        if slot == 65:
            pixels[0] = ink
        tile = Image.frombytes('P', (16, 16), bytes(pixels))
        target.paste(tile, ((slot & 15)*16, (slot >> 4)*16))
    defaults = [0x0000, 0xffdf, 0x10c5, 0x426a, 0xaa89, 0xea67, 0xf4e9, 0xfe4d,
                0x8f0b, 0x3dab, 0x4ebf, 0x3a7b, 0x9bff, 0xf5db, 0xf2af, 0xae57]
    palette = defaults + [((i & 224) << 8) | ((i & 28) << 6) | ((i & 3) * 10) for i in range(16, 256)]
    target.putpalette(bytes(channel for v in palette for channel in
                     (((v >> 11) & 31) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3)))
    gif = tmp/f'sdk-{depth}.gif'
    target.save(gif, optimize=False)
    output = tmp/f'sdk-{depth}.zts'
    p = subprocess.run([sys.executable, sdk/'tools/zeal2gif/gif2zeal.py', '-i', gif,
                        '-o', output, '-t', output, '-p', output.with_suffix('.ztp'), '-b', str(depth), '-c', str(len(ztp)//2)],
                       capture_output=True, text=True)
    if p.returncode:
        raise RuntimeError(p.stderr or p.stdout)
    assert output.read_bytes() == zts
    assert output.with_suffix('.ztp').read_bytes() == ztp


def one_depth(tmp, depth, rom):
    tf = tmp / f'{depth}.img'
    tf.write_bytes(Path(os.environ['ZEAL_TF_BASE']).read_bytes())
    with NativeSession(ROOT, tmp, rom, tf) as app:
        app.boot()
        app.key('DOWN', '_startup_choice', 1, 0)
        app.key('ENTER', '_mode', 8, 0)
        if depth != 1:
            app.key(str(depth), '_bits', depth, 1)
        app.key('ENTER', '_mode', 1, 8)
        assert app.do('rb _font 10')['bytes'][5] == depth
        app.do('expect mem _pixels 0')
        if depth in (4, 8):
            app.key('P', '_palette_page', 1, 0)
        ink = 129 if depth == 8 else 1
        app.key('SPACE', '_pixels', ink, 0)
        if depth == 4:
            app.do('expect mem _palette_page 1')
            app.key('F4', '_mode', 4, 1)
            app.key('ENTER', '_mode', 1, 4)
            actual = app.do('rb _font 10')['bytes']
            assert actual[8:10] == [18, 0], actual
            symbol = next(line.split()[0] for line in (ROOT/'bin/zfe.map').read_text().splitlines()
                          if len(line.split()) > 1 and line.split()[1] == '_font')
            size_low = hex(int(symbol, 16) + 8)
            app.key('U', size_low, 16, 18)
            app.key('R', size_low, 18, 16)
        if depth == 8:
            app.key('F5', '_mode', 3, 1)
            app.key('ESC', '_mode', 1, 3)
            app.key('F3', '_mode', 2, 1)
            app.key('ESC', '_mode', 1, 2)
        app.key('F2', '_mode', 7, 1)
        app.key('ENTER', '_field', 1, 0)
        app.key('ENTER', '_mode', 1, 7)
        app.key('O', '_mode', 7, 1)
        app.key('ENTER', '_field', 1, 0)
        app.key('ENTER', '_mode', 8, 7)
        app.key('ENTER', '_mode', 1, 8)
        app.do(f'expect mem _pixels {ink}')
        print(f'{depth}bpp scripted keyboard retries: {app.retries}')
    image = tf.read_bytes()
    zts = extract(image, 'font000.zts')
    ztp = extract(image, 'font000.ztp')
    stride = 32 * depth
    assert len(zts) == 256 * stride
    assert len(ztp) == (2 * (1 << depth) if depth != 4 else 36)
    assert ztp[:4] == bytes.fromhex('0000 dfff')
    assert zts[65 * stride] == ink << (8 - depth)
    assert not any(zts[:32 * stride] + zts[127 * stride:])
    sdk_match(tmp, depth, zts, ztp, ink)


def main():
    with tempfile.TemporaryDirectory(prefix='zfe-game-') as directory:
        tmp = Path(directory)
        rom = tmp / 'rom.img'
        subprocess.run(['zeal-stage', ROOT/'bin/zfe.bin', rom], check=True)
        for depth in tuple(map(int, sys.argv[1:])) or (1, 2, 4, 8):
            one_depth(tmp, depth, rom)
    print('PASS: requested depths paint/save/reopen; SDK ZTS/ZTP output is an exact match')


if __name__ == '__main__':
    main()

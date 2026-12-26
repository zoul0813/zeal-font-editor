#!/usr/bin/env python3
"""Open the native font editor's exported max-size art in the pinned companions."""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import tempfile

from tf_fixture import seed
from tf_read import extract

SPRITE = 'a4e0008f5305c0b75b4d9faf1f4bdec25a7b7eab'
TILEMAP = '3944d7182e82b76ae69bc9b6cc72cee11f8c6466'


def stamp(data):
    # Documented ZTME asset-change stamp, not a security calculation.
    a = b = 0
    for v in data:
        a = (a + v) & 65535
        b = (b + a) & 65535
    return a | (b << 16)


def shell(command):
    for char in command:
        if char == ':':
            yield from ('press SHIFT', 'run 350000', 'tap SEMICOLON', 'run 350000',
                        'release SHIFT', 'run 350000')
        else:
            key = {'/': 'SLASH', '.': 'PERIOD', ' ': 'SPACE', '\n': 'ENTER'}.get(char, char.upper())
            yield f'tap {key}'
            yield 'run 650000'


def asset_map(name, palette, art, pal, depth):
    count = len(art) // (depth * 32)
    a, p = name.encode(), palette.encode()
    return (b'ZTME' + bytes((1, 1, 1, depth, 1 if depth == 4 else 0, 0, 0, len(a), len(p), 0)) +
            struct.pack('<HHII', count, count - 1, stamp(art), stamp(pal)) + a + p)


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument('sprite', type=Path)
    cli.add_argument('tilemap', type=Path)
    cli.add_argument('exports', type=Path)
    cli.add_argument('evidence', type=Path)
    cli.add_argument('--suite-conversions', action='store_true',
        help='test descendants of the pinned editor baselines on the LAB-84 branch')
    args = cli.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='zfe-companions-') as name:
        tmp = Path(name)
        for repo, ref, exe in ((args.sprite, SPRITE, 'zse'), (args.tilemap, TILEMAP, 'ztme')):
            if args.suite_conversions:
                subprocess.run(['git','-C',repo,'merge-base','--is-ancestor',ref,'HEAD'],check=True)
                assert subprocess.check_output(['git','-C',repo,'branch','--show-current'],
                                               text=True).strip() == 'feature/LAB-84-shared-editor-ui'
            else:
                assert subprocess.check_output(['git', '-C', repo, 'rev-parse', 'HEAD'], text=True).strip() == ref
            rom = tmp/f'{exe}.img'
            subprocess.run(['zeal-stage', repo/'bin'/f'{exe}.bin', rom], check=True)
            for depth in (4, 8):
                basename = f'out{depth}'
                artname, palname, mapname = basename+'.zts', basename+'.ztp', basename+'.ztme'
                art, pal = (args.exports/artname).read_bytes(), (args.exports/palname).read_bytes()
                tf = tmp/f'{exe}-{depth}.tf'
                seed(Path(os.environ['ZEAL_TF_BASE']), tf,
                     {artname: art, palname: pal, mapname: asset_map(artname, palname, art, pal, depth)})
                count = len(art) // (32 * depth)
                command = f'{exe}.bin t:/{artname if exe == "zse" else mapname}\n'
                c = ['run 20000000', *shell(command), 'until _poll 1000000000']
                if exe == 'zse':
                    if depth == 4:
                        c += ['press RIGHT', 'run 350000', 'until _poll 1000000',
                              'release RIGHT', 'run 350000', 'until _poll 1000000', 'expect mem _bits 4']
                    c += ['run 650000', 'press ENTER', 'run 350000', 'until _poll 400000000',
                          'release ENTER', 'run 350000', 'until _poll 1000000', 'expect mem _mode 0',
                          f'expect mem _depth {depth}', f'expect mem _count {count & 255} {count >> 8}',
                          'expect mem _colors 0 1', 'tap END', 'run 15000000', 'until _poll 20000000',
                          f'expect mem _tile {(count - 1) & 255} {(count - 1) >> 8}']
                    last = art[-depth*32:]
                    if depth == 4:
                        last = bytes(i for byte in last for i in (byte >> 4, byte & 15))
                    c += ['expect mem _pixels ' + ' '.join(map(str, last[:16]))]
                else:
                    c += ['expect mem _loaded 1',
                          f'expect mem _info 1 1 {depth} {int(depth == 4)} {count & 255} {count >> 8} '
                          f'{(count - 1) & 255} {(count - 1) >> 8}']
                c += [f'frame 1000000 {exe}-{depth}.ppm']
                p = subprocess.run(['zeal-headless', '--isolated', '--rtc-start', '946684800',
                                    '--console', '--strict', '--format=jsonl', '--rom', rom, '--tf', tf,
                                    '--map', (repo/'bin'/f'{exe}.map').resolve()], text=True,
                                   cwd=args.evidence, input='\n'.join(c)+'\n', capture_output=True, timeout=140)
                (args.evidence/f'{exe}-{depth}.commands').write_text('\n'.join(c)+'\n')
                (args.evidence/f'{exe}-{depth}.jsonl').write_text(p.stdout)
                if p.returncode:
                    raise RuntimeError((exe, depth, p.stdout.splitlines()[-4:], p.stderr))
                after = tf.read_bytes()
                assert extract(after, artname) == art and extract(after, palname) == pal
                print(f'PASS: {exe} opened exported {depth}bpp art ({count} slots, 256 palette entries)')


if __name__ == '__main__':
    main()

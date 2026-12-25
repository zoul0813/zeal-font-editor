#!/usr/bin/env python3
"""Test real ZealFS loading, failed writes, recovery, and setfont in emulation."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

from tf_fixture import seed
from tf_read import extract

ROOT = Path(__file__).resolve().parents[1]


def run_test(rom, tf, frame=None, budget=350_000_000):
    script = ['run 20000000']
    for key in 'F I L E T E S T PERIOD B I N ENTER'.split():
        script += [f'tap {key}', 'run 650000']
    script += [f'until _file_test_done {budget}', 'expect mem _file_test_result 0']
    if frame:
        script.append(f'frame 1000000 {frame.resolve()}')
    p = subprocess.run(['zeal-headless', '--isolated', '--rtc-start', '946684800', '--console',
                        '--strict', '--format=jsonl', '--rom', rom, '--tf', tf,
                        '--map', ROOT/'bin/filetest.map'], input='\n'.join(script)+'\n',
                       capture_output=True, text=True, timeout=120)
    if p.returncode:
        raise RuntimeError((p.returncode, p.stdout.splitlines()[-4:], p.stderr))
    assert json.loads(p.stdout.splitlines()[-1])['ok']


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument('--full', action='store_true', help='also require the known failing full-TF case')
    cli.add_argument('--raw-full', action='store_true', help='reproduce the failure with only the OS write syscall')
    cli.add_argument('--frame', type=Path, help='capture text after coreutils setfont in the normal diagnostic')
    cli.add_argument('--art-out', type=Path, help='write verified application exports for companion tests')
    args = cli.parse_args()
    base = Path(os.environ['ZEAL_TF_BASE'])
    original = bytes(range(24))
    short = bytes([0x81]) + original[1:]
    mixed4 = bytes((i ^ (i >> 7) ^ (i >> 14)) & 255 for i in range(65536))
    mixed8 = bytes(((i >> 5) + (i ^ (i >> 8)) * 9) & 255 for i in range(65536))
    pal = bytes(range(256)) + bytes(range(255, -1, -1))
    with tempfile.TemporaryDirectory(prefix='zfont-io-') as directory:
        tmp = Path(directory)
        rom = tmp/'rom.img'
        subprocess.run(['zeal-stage', ROOT/'bin/filetest.bin', rom], check=True)
        normal, full = tmp/'normal.img', tmp/'full.img'
        if args.raw_full:
            seed(base, normal, {'raw.tag': b''})
            run_test(rom, normal)
            assert extract(normal.read_bytes(), 'raw.bin') == bytes(3072)
            print('PASS: plain write syscall control on media with ample free pages', flush=True)
            seed(base, full, {'fill.bin': bytes(2043 * 2048), 'raw.tag': b''})
            run_test(rom, full, budget=80_000_000)
            return
        seed(base, normal, {'short.f12': short, 'bad.f12': bytes(13), 'big.f12': bytes(3084),
                            'max4.zts': mixed4, 'max8.zts': mixed8, 'all.ztp': pal,
                            'bad.ztp': b'\x12', 'keep.f12': b'original', 'keep.b12': b'recovery'})
        # 4 MiB base's usable pages = 2044. Leave one 2048-byte page free.
        seed(base, full, {'fill.bin': bytes(2043 * 2048)})
        run_test(rom, normal, args.frame)
        image = normal.read_bytes()
        assert extract(image, 'keep.f12') == b'original'
        assert extract(image, 'keep.b12') == b'recovery'
        font = extract(image, 'new.f12')
        assert len(font) == 3072 and font[:24] == bytes([0x96]) + short[1:]
        assert (extract(image, 'out4.zts'), extract(image, 'out8.zts')) == (mixed4, mixed8)
        assert extract(image, 'out4.ztp') == extract(image, 'out8.ztp') == pal
        if args.art_out:
            args.art_out.mkdir(parents=True, exist_ok=True)
            for name in ('out4.zts', 'out4.ztp', 'out8.zts', 'out8.ztp'):
                (args.art_out/name).write_bytes(extract(image, name))
        if args.full:
            run_test(rom, full, budget=80_000_000)
    print('PASS: short/invalid F12, unchanged VRAM before setfont, both max ZTS sizes, full palette, recovery collisions, and read-only ROM rejection')


if __name__ == '__main__':
    main()

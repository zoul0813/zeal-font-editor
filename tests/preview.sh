#!/bin/sh
# Run after a stock ZDE build, with the worker's pinned Zeal OS ROM.
set -eu
cd "$(dirname "$0")/.."
out=${1:-preview-output}
mkdir -p "$out"
# Do not overwrite an existing ROM. Use a new output directory per run.
zeal-stage bin/zfont.bin "$out/preview.img"
base=$PWD
(
  cd "$out"
  zeal-headless --isolated --rtc-start 946684800 --console --strict --format=jsonl \
    --rom preview.img --map "$base/bin/zfont.map" < "$base/tests/preview.commands" > frames.jsonl
)
python3 - "$out" <<'PY'
import json
from pathlib import Path
import sys

p = Path(sys.argv[1])
frames = [json.loads(line)['data'] for line in (p/'frames.jsonl').read_text().splitlines()]
frames = [frame for frame in frames if frame and 'crc32' in frame]
assert len(frames) == 9
assert [(f['width'], f['height']) for f in frames] == [(320, 240)] * 8 + [(640, 480)]
assert (p/'painted.ppm').read_bytes() == (p/'cancel.ppm').read_bytes(), 'Cancel changed the canvas'

def pixel(name, x, y):
    _, _, _, data = (p/(name+'.ppm')).read_bytes().split(b'\n', 3)
    n = (y*320+x)*3
    return data[n:n+3]

cell = (9, 49)
assert pixel('palette-2', *cell) != pixel('painted', *cell), 'Paint did not change the target cell'
assert pixel('selected', *cell) == pixel('palette-2', *cell), 'Enter did not leave the painted glyph'
expected = 'b40b799d b9171cb6 14ce2c5a 9866a185 763508a3 f999d8f7 763508a3 86a3ae2e e0a6ddaa'.split()
assert [f['crc32'] for f in frames] == expected, 'Native preview frames differ from the pinned baseline'
print('PASS: nine native frames; paint differs; cancel exact; Enter selects B; shell exits bitmap mode')
PY

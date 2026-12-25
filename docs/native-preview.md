# Native layout preview

For this historical preview, use commit `befa711aaf54530579130e42f9ac05b389bcbedc`.
For the current `zfe` build use `tests/profile.py` instead.

Build with `zde --no-tty cmake` and run `tests/preview.sh preview-output/retest`
from the worker shell. Use a fresh output directory. Dependencies: stock Zeal OS
SDK `df2a2759cc`, VideoBoard SDK `4583a669ac`, `zeal-stage`, `zeal-headless`
2.0.0-rc2 and Python 3. The pinned ROM must be supplied by `ZEAL_OS_ROM`.
The test stages the executable into a private ROM disk copy; no TF disk or
hardware is involved. See `tests/preview.commands` for the full console input.

Walkthrough: launch `zfont.bin`; `1` shows Current VRAM Font at glyph A.
`N` returns to Start; `2` shows the 8bpp fixture at A. `P` visits palette page 2
(ink 255), then Space paints the upper-left pixel. `F3` opens the 16×8 glyph
browser. Move Right to B; Esc returns to the painted A. Repeat F3 and Right,
then Enter returns to the canvas with B selected. `N` goes to Start and `Q`
exits. The script allows long rendering windows and explicitly sends some
modal keys more than once; this is a layout and interaction test, not a
keyboard latency or repeat acceptance test. No physical claims are made.

The original PPMs are 320×240 from indexed bitmap mode 3 (320×200 active,
20-line top/bottom borders); the restored Zeal OS screen is 640×480. The test
checks exact frame CRCs, a changed target pixel and byte-for-byte equality
of the painted and canceled screens. Six high palette indices are reserved
for the UI; the fixture uses an approximate RGB565 display match there.

The preview does not implement file I/O, undo, the real starter, full menus,
exact palette display, or banked storage. Preview stack use is not measured.
Full-canvas and browser-entry redraws still need profiling; the canvas
already updates only the changed cell/cursor plus relevant previews on edits.

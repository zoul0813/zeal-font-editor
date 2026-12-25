# Zeal Font Editor

A native Zeal OS companion to the sprite and tilemap editors. **This is an
engineering build, not a release.** On the pinned Zeal OS ROM, a TF write that
runs out of filesystem pages may not return to the application. Use only a
disposable test card or private image with ample space. Do not edit original
assets in place. No hardware acceptance or merge is implied.

## Run

Unpack the TF-root ZIP to a disposable, writable TF. In ZShell run
`T:/zfont.bin` (substitute the mounted TF drive letter). This is an application,
not firmware. The ZIP includes the [keyboard guide](docs/tf-guide.txt), Arcade
16's editable source and a 1bpp `.zts`/`.ztp` sample.

- **Current VRAM Font:** edits a copy of the live 256-glyph font, without
  changing the live font. `.f12` is 8×12, 1bpp with the leftmost pixel at MSB.
  A nonempty short file of whole glyphs overlays the captured prefix; exports
  are always 3,072 bytes and load with coreutils `setfont`.
- **New Game Font:** Arcade 16 is 16×16, with printable ASCII at its byte IDs
  and other slots blank. Index 0 is the starter background. Edit the source
  in `assets/arcade16.txt`; regenerate with `tools/starter.py` (see `--help`).
  Open raw uncompressed `.zts` by selecting its depth: 32/64/128/256 bytes
  per glyph at 1/2/4/8bpp. The respective slot limits are 512/512/512/256.
  1/2bpp target SDK tools; 4/8bpp also open in the pinned companion editors.
- `.ztp` is little-endian RGB565. Accept a blank path for same-stem lookup,
  or select a different palette. Missing entries use defaults; editing a
  missing entry explicitly extends the stored palette. At 4bpp, bank
  selection changes preview/edit colors without remapping the tile data.
- F3 browses glyphs, Space paints and F2 saves; F1 opens help. F10 opens
  menus, including Glyph > Append Blank. Keyboard only. Undo/redo tracks
  the last 20 pixel/palette edits. An append does not shift existing slots.
- Overwrite requires confirmation. The editor keeps recovery copies before
  replacing originals; paired ZTS/ZTP writes are not atomic. An existing
  `.b12`, `.bts` or `.btp` stops overwrite; the guide explains recovery.

## Build and verify

From the checkout run `zde --no-tty cmake`. This uses stock Zeal OS SDCC/CMake
and the ZVB SDK. The executable and linker map are `bin/zfont.bin` and
`bin/zfont.map`. Files named `fonttest` and `filetest` are diagnostics only.
See [engineering verification](docs/verification.md) for the commands and the
full-media failure reproduction. See [native preview](docs/native-preview.md)
for the earlier interaction-only milestone.

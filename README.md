# Zeal Font Editor

A native Zeal OS companion to the sprite and tilemap editors. Tested in emulation; hardware acceptance is separate. Keep ample
free space and back up originals: on the pinned Zeal OS ROM a full TF card
can interrupt a save without returning an error to the editor.

## Run

Unpack the TF-root ZIP to a writable TF. In ZShell run
`T:/zfe.bin` (substitute the mounted TF drive letter). This is an application,
not firmware. The ZIP includes the [keyboard guide](docs/tf-guide.txt), Arcade
16's editable source and a 1bpp `.zts`/`.ztp` sample, also checked in under
[`examples/`](examples/). When opening `arcade16.zts`, choose 1bpp and leave
the palette path blank to use `arcade16.ztp` beside it. At launch, use Up/Down and Enter, or Esc to return to ZShell.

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
and the ZVB SDK. The executable and linker map are `bin/zfe.bin` and
`bin/zfe.map`. Files named `fonttest` and `filetest` are diagnostics only.
See [engineering verification](docs/verification.md) for the commands and the
full-media failure reproduction. See [native preview](docs/native-preview.md)
for the earlier interaction-only milestone.

### Shared Zeal UI build (LAB-84)

In ZDE with the Zeal OS and VideoBoard SDKs installed, install ZUI through
the Software Collection and build from this editor's root:

```sh
zde --no-tty deps install zui
zde --no-tty cmake
```

`UI-PIN` names the exact SDK source revision used for this review. Use a
catalog with that pin; for the unpublished LAN entry see the
[review catalog setup](https://tmaster.local:13443/retro-lab/zeal-ui-lib/src/branch/feature/LAB-84-shared-editor-ui/docs/suite-build.md#software-collection-setup).
ZDE sets `ZUI_PATH`; no manual path configuration is needed.

The editor discovers `ZUI::Core` and `ZUI::SuiteTheme` through CMake.
There is no source copy and no build-time dependency fetch. UI palette indices and
bitmap display are separate from the serialized document and its palette.

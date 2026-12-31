# Zeal Font Editor

Edit the Zeal 8-bit Computer's 8×12 system font or draw 16×16 game glyphs. Save system fonts as `.f12` and game fonts as raw `.zts` tilesets with `.ztp` palettes.

![Editing the Arcade 16 capital A in Zeal Font Editor on the native emulator](examples/editor.png)

## Install and build

With [Zeal Development Environment (ZDE)](https://github.com/zoul0813/zeal-dev-environment) installed, run these commands from the editor checkout:

```sh
zde deps install zos zvb coreutils zgdk zui
zde cmake
```

## Update

From the editor checkout, pull the latest source, sync the dependencies, and rebuild:

```sh
git pull --ff-only
zde deps install zos zvb coreutils zgdk zui
zde cmake
```

Replace the executable on your TF card with the newly built copy from `bin/`.

## Run

Copy `bin/zfe.bin` and the [Arcade 16 example files](examples/) (`arcade16.zts` and `arcade16.ztp`) to the same directory on a writable TF card. In ZShell, change to that directory and run:

```sh
./zfe.bin arcade16.zts
```

Use the matching palette and select **1 BPP**. Paint with **Space** or browse glyphs with **F3**. Launch without an argument to choose **Current VRAM Font**, **New Game Font**, or **Open**. You can also pass an `.f12` path at launch. See the [keyboard guide](docs/tf-guide.txt) for the full controls.

## Controls

Press **F10** to open the menus and **F1** for help. Use the arrow keys and Enter to choose a command, or click with a ZealOS `#MOUS` mouse. Use **F2** to save, **A** to save a copy, and **Q** to quit.

- **Arrows** move the cursor. **Space** paints and **Backspace** erases.
- **Page Up / Page Down** step through glyphs. **F3** opens the glyph browser.
- **F4** edits colors and **F5** previews the exact palette.
- **U / R** undo or redo up to 20 pixel and palette edits.
- **Glyph → Append Blank** adds a game glyph at the end and keeps existing slot numbers.

## File formats

- **Current VRAM Font:** edits a copy of the live 256-glyph font, without
  changing the live font. `.f12` is 8×12, 1bpp with the leftmost pixel at MSB.
  A nonempty short file of whole glyphs overlays the captured prefix; exports
  are always 3,072 bytes and load with coreutils `setfont`.
- **New Game Font:** Arcade 16 is 16×16, with printable ASCII at its byte IDs
  and other slots blank. Index 0 is the starter background. See the
  [Arcade 16 source](assets/README.md) to edit the starter artwork.
- **Raw game fonts:** select the depth when opening an uncompressed `.zts`.
  At 1, 2, 4, and 8bpp, each glyph takes 32, 64, 128, and 256 bytes,
  respectively. Up to 512 glyphs fit at 1, 2, and 4bpp, or 256 at 8bpp.
  Sprite Editor and Tilemap Editor open 4bpp and 8bpp tilesets.
- `.ztp` is little-endian RGB565. Accept a blank path for same-stem lookup,
  or select a different palette. Missing entries use defaults; editing a
  missing entry explicitly extends the stored palette. At 4bpp, bank
  selection changes preview/edit colors without remapping the tile data.

## Save and recovery

Overwrite requires confirmation. The editor keeps recovery copies before
replacing originals. The tileset and palette are written separately. An existing
`.b12`, `.bts` or `.btp` blocks overwrite. Back up originals and leave space
for recovery files. Some ZealOS builds can hang during a save if the TF card
fills up. See [verification](docs/verification.md) for the affected ROM and
reproduction details.

## Test

See [verification](docs/verification.md) for format checks, emulator tests, and the TF package workflow.

## License

[Apache License 2.0](LICENSE).

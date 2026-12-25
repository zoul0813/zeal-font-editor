# Zeal Font Editor

Native Zeal OS font editor for working on the 8×12 text font and 16×16
fonts for games. This revision is the **native interaction preview**, not
a release or a tool to use on working files.

The text option reads the 256 live VRAM glyphs before switching video mode
and edits the RAM copy. The game option in this preview uses a synthetic
8bpp fixture to show all 256 swatches across both palette pages; it is **not**
the game starter font. Only the fixture's A is editable. Other fixture IDs
are intentionally distinct to demonstrate selecting a different glyph.
Menu headings and file controls are placeholders. Nothing is saved.

Product decisions (LAB-83): the eventual `.f12` editor uses live VRAM as its
starter without ever writing back to it; the game editor defaults to a new
bundled 1bpp starter and uses raw ZTS/ZTP at 1/2/4/8bpp. Mouse is out of v1.
See [preview reproduction](docs/native-preview.md) for checks and limitations.

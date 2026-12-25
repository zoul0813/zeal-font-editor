# Zeal Arcade game starter

`arcade16.txt` is the editable source: a distinct 16×16 cell per printable
ASCII byte, with margins, lowercase forms and punctuation. The monospaced
bitmap uses index 0 for background and index 1 for its single ink color.
Open it in Zeal Font Editor via **New Game Font**; choosing a deeper format
preserves these indices but allows painting with additional colors.

| Slots | Initial content |
|---|---|
| 0–31 | Blank |
| 32 | Space (blank) |
| 33–126 | Printable ASCII at the slot matching its byte value |
| 127–255 | Blank |

Run `python3 tools/starter.py` after changing the art. Use
`python3 tools/starter.py --check --samples path/to/output` to validate the
embedded table and write a 256-tile 1bpp SDK sample. This is original artwork
for the editor, not the font read from Zeal VRAM.

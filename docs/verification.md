# Engineering verification

**Known kernel limitation (not an editor release gate):** the pinned ROM failed to return cleanly from the ZealFS
v2 write path when the private TF image ran out of allocation pages. Keep free space and back up originals. Recovery copies and dirty-state handling
cover errors the OS returns; they cannot recover control from an OS syscall
that fails to return to the caller. The public Zeal OS VFS in the pinned SDK
has no free-space query. No raw-device, ROM-address or kernel-patch workaround
is included. Hardware has not been tested.

## Build and run

Use stock `zde --no-tty cmake`, Zeal OS SDK `df2a2759cc` and VideoBoard SDK
`4583a669ac`. Tests use Zeal Native Emulator `2.0.0-rc2`, `zeal-stage`, Python
3, Pillow for the SDK comparison, and a host C99 compiler for the format
tests. Use the supplied `$ZEAL_OS_ROM` and clean `$ZEAL_TF_BASE`. Never pass
working media to these tests. Reference input SHA-256:

- ROM: `9ad67bd648e20c449fd9ee28aebb8709fa4bbc34e372df1bc3c8e8b6c2713b5c`
- TF base: `78d829934a5acbc491bd828c792980a96dead5f2390f107f653219291c511a20`

```sh
CC=gcc tests/format.sh
python3 tools/starter.py --check
tests/document_native.sh
python3 tests/text_workflow.py
python3 tests/game_workflow.py
mkdir -p preview-output/verify
python3 tests/files_workflow.py --frame preview-output/verify/setfont.ppm --art-out preview-output/verify/art
python3 tests/profile.py preview-output/verify/native
python3 tests/companions.py /path/to/pinned/sprite /path/to/pinned/tilemap preview-output/verify/art preview-output/verify/companions
python3 tools/package.py preview-output/zfe-engineering.zip
python3 tests/package_workflow.py preview-output/zfe-engineering.zip
```

For the companion test, build [Sprite Editor](https://github.com/zoul0813/zeal-sprite-editor)
at `a4e0008f5305c0b75b4d9faf1f4bdec25a7b7eab`
and [Tilemap Editor](https://github.com/zoul0813/zeal-tilemap-editor) at
`3944d7182e82b76ae69bc9b6cc72cee11f8c6466` using ZDE in their own checkouts.
The test opens actual exports at 512×4bpp and 256×8bpp in both programs.
To test the current default-branch builds, use the same command with those
checkouts and add `--suite-conversions`. Both checkouts must contain the pinned
baseline commits.

`tests/document_native.sh` exhausts RAM during candidate allocation and
checks the active document survives. The file diagnostic checks a short
asymmetric F12, malformed input, unchanged live VRAM, and the exported font
via coreutils `setfont` before capturing the shell. It also checks max-size
exports byte-for-byte, last slots, read-only ROM rejection and recovery
collisions. Native keyboard runs cover save/reopen, pixel and palette
undo/redo, discard cancel, palette paging and SDK byte comparisons.

## Historical full-media reproduction (optional, known ROM failure)

```sh
python3 tests/files_workflow.py --raw-full
python3 tests/files_workflow.py --full
```

The raw diagnostic opens a file and issues twelve 256-byte stock SDK
`write()` calls. The ample-space control returns and writes all 3,072 bytes.
The second private fixture leaves only one 2,048-byte allocation page free;
the diagnostic does not reach its completion checkpoint after 80 million
T-states. `--full` reaches the same condition through the editor save core.
Keep both tests failing until they really return a correct result. The
plain syscall case isolates the failure from the editor. As a source lead,
`kernel/fs/zealfs_v2.asm` at the pinned SDK revision pushes a saved parameter
in `_zos_zealfs_browse_allocate` but the allocation-error path returns
without popping it. This source observation is not a verified kernel patch.
A failed disk write may leave a partial file. No working media were used.

## Memory and timing

`bin/zfe.map` reports `_INITIALIZED` 3 B, `_BSS` 163 B and `_DATA` 7,279 B
(7,445 B combined). `tests/profile.py` checks the launch chooser, all five
menu tabs, dropdown restoration, glyph stepping, cursor moves and a 2 KiB
runtime stack canary. It compares native frames for bounded launch/menu
selection changes and glyph updates, and requires an exact match after the
menu closes. The production renderer clips the restore to the old menu
rectangle; glyph changes draw only changed pixel rows and the glyph label
and samples. Browser entry and changes to the thumbnail page still redraw
that view on purpose.

Native 8bpp dispatch → poll at 10 MHz: cursor 102k T-states, paint 295k,
menu row movement 935k, tab switches 1.94–2.82M, glyph A → blank slot 255
1.59M, and blank → blank glyph step 552k. These are CPU intervals, not
screen refresh intervals or hardware input latency. The sprite editor
reports 185,432 cycles for movement and 107,480 for a mark with a different
measurement window. The revised test verifies repeated discrete cursor
steps, not physical keyboard typematic behavior.

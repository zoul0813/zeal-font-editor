# Engineering verification

**Release blocker:** the pinned ROM failed to return cleanly from the ZealFS
v2 write path when the private TF image ran out of allocation pages. Do not
use this build on working media. Recovery copies and dirty-state handling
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
python3 tools/package.py preview-output/zfont-engineering.zip
python3 tests/package_workflow.py preview-output/zfont-engineering.zip
```

For the companion test, build the sprite editor at
`zoul0813/zeal-sprite-editor` `a4e0008f5305c0b75b4d9faf1f4bdec25a7b7eab`
and the tilemap editor at `retro-lab/zeal-tilemap-editor`
`3944d7182e82b76ae69bc9b6cc72cee11f8c6466` using ZDE in their own checkouts.
The test opens actual exports at 512×4bpp and 256×8bpp in both programs.

`tests/document_native.sh` exhausts RAM during candidate allocation and
checks the active document survives. The file diagnostic checks a short
asymmetric F12, malformed input, unchanged live VRAM, and the exported font
via coreutils `setfont` before capturing the shell. It also checks max-size
exports byte-for-byte, last slots, read-only ROM rejection and recovery
collisions. Native keyboard runs cover save/reopen, pixel and palette
undo/redo, discard cancel, palette paging and SDK byte comparisons.

## Full-media reproduction (currently failing)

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

`bin/zfont.map` reports `_INITIALIZED` 3 B, `_BSS` 163 B and `_DATA` 7,272 B,
7,438 B combined; static allocation ends at `0xBA81`. The runtime 2 KiB
canary at `0xF000..0xF7FF` remained intact through the profiled edit,
browser, exact-color view, and cursor sequence. Native 8bpp dispatch to
next input poll at 10 MHz: Right 93,219 T-states; Left 93,098; paint
286,390; F3 screen entry 14,968,945. The sprite editor reports 185,432
cycles for movement and 107,480 for a mark from key injection to poll;
these are context, not a like-for-like timing comparison. Ten directional
make/break pairs at 60 ms spacing all arrived without retries in the
profile. This does not establish hardware typematic behavior. The full
8bpp browser draw is visibly slower than an incremental edit.

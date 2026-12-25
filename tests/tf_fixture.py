"""Seed the worker's clean disposable TF fixture with flat test files.

This is intentionally not a general ZealFS writer. Layout constants are
from Zeal-8-bit-OS df2a2759cc, kernel/fs/zealfs_v2.asm. Refuses images with
non-empty roots and only emits to a newly created output path.
"""
from struct import pack_into, unpack_from
from pathlib import Path


def seed(base_path: Path, output_path: Path, files: dict[str, bytes]):
    img = bytearray(base_path.read_bytes())
    assert img[510:512] == b'\x55\xaa' and img[450] == ord('Z')
    base, sectors = unpack_from('<II', img, 454)
    base *= 512
    assert img[base:base+2] == b'Z\2'
    bitmap, free, shift = unpack_from('<HHB', img, base + 2)
    page = 256 << shift
    total = sectors * 512 // page
    fat = base + page
    root = base + ((bitmap + 7 + 31) & ~31)
    assert 1 <= shift <= 8 and 3 <= total <= bitmap * 8
    assert free == total - 3 and not any(img[root:fat])
    for i in range(bitmap * 8):
        assert bool(img[base+7+i//8] & (1 << (i % 8))) == (i < 3 or i >= total)
    assert len(files) <= (fat - root) // 32
    slot, cluster = root, 3
    for name, contents in files.items():
        assert 0 < len(name) <= 16 and all(c.isascii() and (c.isalnum() or c in '._-') for c in name)
        chunks = (len(contents) + page - 1) // page
        assert cluster + chunks <= total, name
        pack_into('<B16sHI8sB', img, slot, 0x80, name.encode(), cluster if chunks else 0,
                  len(contents), bytes.fromhex('20 00 01 01 07 00 00 00'), 0)
        slot += 32
        for i in range(chunks):
            off = base + cluster * page
            part = contents[i*page:(i+1)*page]
            img[off:off+len(part)] = part
            pack_into('<H', img, fat + 2*cluster, cluster + 1 if i + 1 < chunks else 0)
            img[base + 7 + cluster // 8] |= 1 << (cluster & 7)
            cluster += 1
    pack_into('<H', img, base + 4, total - cluster)
    with output_path.open('xb') as fd:
        fd.write(img)

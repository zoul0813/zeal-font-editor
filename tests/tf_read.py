"""Read files from the root of the test worker's disposable ZealFS v2 TF.

Layout: Zeal-8-bit-OS df2a2759cc, kernel/fs/zealfs_v2.asm.
Not an installer or filesystem writer.
"""
from struct import unpack_from


def extract(image, name):
    def u16(pos):
        return unpack_from('<H', image, pos)[0]

    assert image[510:512] == b'\x55\xaa' and image[450] == ord('Z')
    base = unpack_from('<I', image, 454)[0] * 512
    assert image[base:base+2] == b'Z\2'
    bitmap_bytes = u16(base+2)
    shift = image[base+6]
    assert 1 <= shift <= 8, 'fixture should have a 16-bit FAT'
    page = 256 << shift
    fat = base + page
    root = base + ((bitmap_bytes + 7 + 31) & ~31)
    assert root < fat
    for entry in range(root, fat, 32):
        flags, raw_name, cluster, size = unpack_from('<B16sHI', image, entry)
        if flags & 128 and raw_name.rstrip(b'\0').decode('ascii') == name:
            assert not flags & 1, 'not a normal file'
            visited = set()
            result = bytearray()
            while size:
                assert cluster and cluster not in visited
                visited.add(cluster)
                off = base + cluster * page
                count = min(size, page)
                assert off + count <= len(image)
                result.extend(image[off:off+count])
                size -= count
                cluster = u16(fat + cluster * 2)
            return bytes(result)
    raise FileNotFoundError(name)

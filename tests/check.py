"""Check the executable and Aroma menu names in a WUHB bundle."""
import configparser
import gzip
from pathlib import Path
import struct
import sys


def files(data):
    magic, size, dh, _, dirs, ds, _, _, entries, length, base = struct.unpack_from(">4sI9Q", data)
    if magic != b"WUHB" or size != 80 or not size <= base <= dh <= len(data):
        raise ValueError("En-tête WUHB invalide")

    def table(pos, total, fmt):
        start, end = pos, pos + total
        if not dh <= pos <= end <= len(data):
            raise ValueError("Table hors limites")
        while pos < end:
            fields = struct.unpack_from(fmt, data, pos)
            name = pos + struct.calcsize(fmt)
            after = name + ((fields[-1] + 3) & ~3)
            if after > end:
                raise ValueError("Nom tronqué")
            yield pos - start, fields, data[name:name + fields[-1]].decode()
            pos = after

    roots = {i: name for i, fields, name in table(dirs, ds, ">6I") if fields[0] == 0}
    result = {}
    for _, (parent, _, offset, count, _, _), name in table(entries, length, ">IIQQII"):
        if parent not in roots:
            continue
        key = roots[parent], name
        if key in result or base + offset + count > dh:
            raise ValueError("Entrée de fichier invalide")
        result[key] = data[base + offset:base + offset + count]
    return result


def check(bundle, rpx):
    contents = files(bundle)
    if not rpx.startswith(b'\x7fELF\x01\x02') or contents['code', 'root.rpx'] != rpx:
        raise ValueError("RPX absent ou différent")
    meta = configparser.ConfigParser(interpolation=None)
    meta.read_string(contents['meta', 'meta.ini'].rstrip(b'\0').decode())
    for key, expected in {
        'longname': 'Gamepad Tester for Wii U',
        'shortname': 'Gamepad Tester for Wii U',
        'author': '',
    }.items():
        if meta.get('menu', key) != expected:
            raise ValueError(key)
    for name, dimensions in {
        'iconTex': (128, 128),
        'bootTvTex': (1280, 720),
        'bootDrcTex': (854, 480),
    }.items():
        image = gzip.decompress(contents['meta', name + '.tga.gz'])
        depth = 32 if name == 'iconTex' else 24
        width, height = dimensions
        if (len(image) < 18 or image[1:3] != bytes([0, 2])
                or struct.unpack_from('<HHB', image, 12) != (width, height, depth)
                or len(image) < 18 + image[0] + width * height * (depth // 8)):
            raise ValueError(name)


if __name__ == '__main__':
    check(*(Path(arg).read_bytes() for arg in sys.argv[1:]))
    print("Paquet WUHB vérifié, RPX identique et identité Gamepad Tester for Wii U conforme.")

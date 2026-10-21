"""Write the identity colour grading strip that the client reads from
image/ColorGrading.png.

The strip holds SIZE tiles of SIZE x SIZE pixels (width SIZE*SIZE, height SIZE):
inside a tile red grows to the right and green downward, and blue selects the
tile. Grade a screenshot in an image editor, apply the same adjustments to this
strip, save it as image/ColorGrading.png under the client directory and the
renderer applies them to the tone-mapped image. Sizes 16 to 64 are accepted.

usage: python tools/make_color_grading_strip.py OUTPUT.png [--size 32]
"""
import argparse
import struct
import sys
import zlib


def identity_rows(size):
    for green in range(size):
        row = bytearray()
        for blue in range(size):
            for red in range(size):
                row += bytes((round(255 * red / (size - 1)), round(255 * green / (size - 1)),
                              round(255 * blue / (size - 1))))
        yield bytes(row)


def png(width, height, rows):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)
    raw = b''.join(b'\x00' + row for row in rows)
    header = struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)
    return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b'')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('output')
    parser.add_argument('--size', type=int, default=32)
    arguments = parser.parse_args()
    if not 16 <= arguments.size <= 64:
        parser.error('size must be 16 to 64')
    size = arguments.size
    with open(arguments.output, 'wb') as stream:
        stream.write(png(size * size, size, identity_rows(size)))
    return 0


if __name__ == '__main__':
    sys.exit(main())

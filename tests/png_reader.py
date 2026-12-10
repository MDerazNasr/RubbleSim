"""Read our PNGs with the standard library only (P9.2, P9.9).

The tests' Python may not have Pillow, and our PNGs are simple: one
image, no interlacing, either 8-bit RGB/RGBA or 16-bit greyscale (depth
and object ids, P9.9). read_png returns (width, height, channels, rows)
where rows is a list of bytes objects, top row first; read_png16 returns
(width, height, rows) with each row a list of 0-65535 numbers. Raises
ValueError for anything else, including a file that isn't a PNG.
"""

import struct
import zlib

SIGNATURE = b"\x89PNG\r\n\x1a\n"


def read_png(path):
    data = open(path, "rb").read()
    if not data.startswith(SIGNATURE):
        raise ValueError(f"{path} is not a PNG")
    at = len(SIGNATURE)
    width = height = channels = None
    compressed = b""
    while at < len(data):
        length, kind = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + length]
        at += 12 + length
        if kind == b"IHDR":
            width, height, depth, colour, _, _, interlace = struct.unpack(
                ">IIBBBBB", body)
            if interlace != 0 or (depth, colour) not in (
                    (8, 2), (8, 6), (16, 0)):
                raise ValueError(f"{path}: unsupported PNG kind")
            channels = {2: 3, 6: 4, 0: 1}[colour]
            bytes_per_pixel = channels * depth // 8
        elif kind == b"IDAT":
            compressed += body
        elif kind == b"IEND":
            break
    raw = zlib.decompress(compressed)
    stride = width * bytes_per_pixel
    step = bytes_per_pixel  # filters look one whole pixel to the left
    rows, previous = [], bytearray(stride)
    for y in range(height):
        start = y * (stride + 1)
        kind = raw[start]
        row = bytearray(raw[start + 1:start + 1 + stride])
        for i in range(stride):
            left = row[i - step] if i >= step else 0
            up = previous[i]
            corner = previous[i - step] if i >= step else 0
            if kind == 1:
                row[i] = (row[i] + left) & 0xFF
            elif kind == 2:
                row[i] = (row[i] + up) & 0xFF
            elif kind == 3:
                row[i] = (row[i] + (left + up) // 2) & 0xFF
            elif kind == 4:
                guess = left + up - corner
                pa, pb, pc = abs(guess - left), abs(guess - up), abs(guess - corner)
                best = left if pa <= pb and pa <= pc else up if pb <= pc else corner
                row[i] = (row[i] + best) & 0xFF
        rows.append(bytes(row))
        previous = row
    return width, height, channels, rows


def read_png16(path):
    width, height, channels, rows = read_png(path)
    if channels != 1:
        raise ValueError(f"{path} is not a 16-bit greyscale PNG")
    # PNG stores 16-bit samples high byte first.
    return width, height, [
        [row[2 * x] << 8 | row[2 * x + 1] for x in range(width)]
        for row in rows]

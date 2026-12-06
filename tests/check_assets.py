"""Check the art in assets/ (P7.3).

Usage: check_assets.py <rubblesim executable> <source folder> <scratch folder>

- Every texture in assets/manifest.json exists, is a PNG with its layout's
  proportions (box 3:2, cylinder 1:1, sphere 2:1) and, on shapes, no clear
  pixels (a clear texel would be a hole).
- Every texture a scenario names (configs/, tests/data/) exists.
- The credits name the tileset's author and licence, and its licence file
  is there.
- The textures are exactly what scripts/make_textures.py makes (run again
  into the scratch folder and compared byte for byte), so the committed
  files and the script can't drift apart. That needs Pillow and numpy; if
  no Python here has them, this one check says it was skipped.
- The gallery scenario draws with no texture warnings.

Only the standard library is used to read PNGs, so this runs on any Python.
"""

import json
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import zlib

app, source, scratch = sys.argv[1], pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3])
assets = source / "assets"


def read_png(path):
    """(width, height, rows of RGBA bytes) for an 8-bit RGBA, non-interlaced
    PNG: the kind the texture script writes."""
    data = path.read_bytes()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", f"{path}: not a PNG"
    pos, idat = 8, b""
    width = height = None
    while pos < len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        if kind == b"IHDR":
            width, height, depth, colour, _, _, interlace = struct.unpack(">IIBBBBB", body)
            assert (depth, colour, interlace) == (8, 6, 0), \
                f"{path}: expected 8-bit RGBA, not interlaced"
        elif kind == b"IDAT":
            idat += body
        pos += 12 + length
    raw = zlib.decompress(idat)
    stride = width * 4
    rows, prev = [], bytearray(stride)
    for y in range(height):
        start = y * (stride + 1)
        kind, line = raw[start], bytearray(raw[start + 1:start + 1 + stride])
        for x in range(stride):  # undo the row's filter
            a = line[x - 4] if x >= 4 else 0
            b = prev[x]
            c = prev[x - 4] if x >= 4 else 0
            if kind == 1:
                line[x] = (line[x] + a) & 255
            elif kind == 2:
                line[x] = (line[x] + b) & 255
            elif kind == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif kind == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pred = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                line[x] = (line[x] + pred) & 255
        rows.append(bytes(line))
        prev = line
    return width, height, rows


manifest = json.loads((assets / "manifest.json").read_text())
RATIO = {"box": (3, 2), "cylinder": (1, 1), "sphere": (2, 1)}
for name, layout in manifest.items():
    path = assets / name
    assert path.exists(), f"{name} is in the manifest but missing"
    width, height, rows = read_png(path)
    if layout in RATIO:
        a, b = RATIO[layout]
        assert width * b == height * a, f"{name}: {width} x {height} isn't {a}:{b}"
        clear = sum(1 for row in rows for alpha in row[3::4] if alpha < 255)
        assert clear == 0, f"{name}: {clear} clear pixels on a {layout}"
print(f"{len(manifest)} textures: right proportions, no holes")

named = set()
for scenario in list((source / "configs").glob("*.json")) + \
        list((source / "tests/data").glob("*.json")):
    named.update(re.findall(r'"texture"\s*:\s*"([^"]+)"', scenario.read_text()))
missing = [t for t in named if t != "checker" and t != "no_such_texture.png"
           and not (assets / t).exists()]
assert not missing, f"scenarios name missing textures: {missing}"
print(f"{len(named)} textures named by scenarios: all there")

credits = (assets / "CREDITS.md").read_text()
assert "2D!PIXX" in credits and "Jana Ochse" in credits and "CC BY 4.0" in credits
assert (assets / "third_party/2dpixx/LICENSE.TXT").exists()
print("credits: tileset author and licence named")

python = None
for candidate in [sys.executable, shutil.which("python3")]:
    if candidate and subprocess.run([candidate, "-c", "import PIL, numpy"],
                                    capture_output=True).returncode == 0:
        python = candidate
        break
if python is None:
    print("SKIPPED: regenerating the textures needs Pillow and numpy")
else:
    out = scratch / "assets_again"
    shutil.rmtree(out, ignore_errors=True)
    subprocess.run([python, str(source / "scripts/make_textures.py"), str(out)],
                   check=True, capture_output=True)
    for name in manifest:
        assert (out / name).read_bytes() == (assets / name).read_bytes(), \
            f"{name} differs from what the script makes now: run " \
            "python3 scripts/make_textures.py and commit the result"
    print("the committed textures are exactly what the script makes")

result = subprocess.run([app, "--scenario", str(source / "tests/data/asset_gallery.json"),
                         "--screenshot", str(scratch / "gallery.ppm")],
                        capture_output=True, text=True, check=True)
assert "warning" not in result.stderr, result.stderr
print("assets ok")

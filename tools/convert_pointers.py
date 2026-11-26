#!/usr/bin/env python3
"""Regenerate assets/pointers/*.la from the Arrows module's PNG artwork.

The art is white-on-transparent with grey shading, so it is kept as two bytes a
pixel: grey, then straight alpha. The two large sheets are area-filtered down to
256 px in premultiplied space, which is what a mipmap would have done, and the
runtime builds the smaller levels from that. Normal builds need no Pillow; run this
only when the artwork changes:

    tools/convert_pointers.py ~/source/onyx_1.8.9/src/main/resources/assets/onyx/textures/pointers
"""
import argparse
from pathlib import Path
from PIL import Image

SIZES = {'outline': 256, 'solid': 256, 'chevron': 120}

parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
parser.add_argument('source', type=Path, help='directory holding outline.png, solid.png and chevron.png')
args = parser.parse_args()
root = Path(__file__).resolve().parent.parent
for name, size in SIZES.items():
    image = Image.open(args.source / (name + '.png')).convert('RGBA')
    if image.size != (size, size):
        image = image.convert('RGBa').resize((size, size), Image.Resampling.BOX).convert('RGBA')
    out = bytearray()
    for r, g, b, a in image.getdata():
        out += bytes(((r * 299 + g * 587 + b * 114 + 500) // 1000, a))
    target = root / 'assets' / 'pointers' / (name + '.la')
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(bytes(out))
    print('Generated', target.relative_to(root), f'{size}x{size}')

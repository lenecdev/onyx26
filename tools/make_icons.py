#!/usr/bin/env python3
"""Turn the supplied monochrome SVG icons into alpha masks Onyx can pack.

macOS only, and run by hand: the masks it writes are committed, exactly like
assets/intro_logo.rgba. Quick Look is the rasterizer because it is the one SVG
renderer every macOS host already has, and it composites onto white, so coverage
is recovered from luminance rather than read from an alpha channel.

    python3 tools/make_icons.py <name>=<file.svg> ...
"""
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image

SIZE = 128
RENDER = 1024
MARGIN = 2


def mask_from(svg: Path) -> Image.Image:
    with tempfile.TemporaryDirectory() as out:
        subprocess.run(["qlmanage", "-t", "-s", str(RENDER), "-o", out, str(svg)],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        rendered = next(Path(out).glob("*.png"))
        image = np.asarray(Image.open(rendered).convert("RGB"), dtype=np.float32)



    luminance = image @ np.array([0.2126, 0.7152, 0.0722], dtype=np.float32)
    ink = 255.0 - luminance
    peak = float(ink.max())
    if peak <= 1:
        raise SystemExit(f"{svg.name}: rendered blank")
    coverage = np.clip(ink / peak, 0.0, 1.0)
    alpha = Image.fromarray((coverage * 255.0 + 0.5).astype(np.uint8), mode="L")
    box = alpha.getbbox()
    if box is None:
        raise SystemExit(f"{svg.name}: no ink")
    alpha = alpha.crop(box)


    inner = SIZE - 2 * MARGIN
    scale = min(inner / alpha.width, inner / alpha.height)
    fitted = alpha.resize((max(1, round(alpha.width * scale)), max(1, round(alpha.height * scale))),
                          Image.LANCZOS)
    canvas = Image.new("L", (SIZE, SIZE), 0)
    canvas.paste(fitted, ((SIZE - fitted.width) // 2, (SIZE - fitted.height) // 2))
    return canvas


def main() -> None:
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    out_dir = Path(__file__).resolve().parent.parent / "assets" / "icons"
    out_dir.mkdir(parents=True, exist_ok=True)
    for pair in sys.argv[1:]:
        name, _, path = pair.partition("=")
        mask = mask_from(Path(path).expanduser())
        target = out_dir / f"{name}.mask"
        target.write_bytes(mask.tobytes())
        print(f"{target.relative_to(out_dir.parent.parent)}  {SIZE}x{SIZE}  {target.stat().st_size} bytes")


if __name__ == "__main__":
    main()

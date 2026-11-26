#!/usr/bin/env python3
"""Compile the vendored Feather SVG subset to native ImGui paths.

Authoring only: pip install svgpathtools==1.7.2 shapely==2.1.2, then run this script.
The generated header is checked in; builds need neither this package nor a network.
Use --check to compare the generated paths without writing them.
"""
import argparse
import math
from pathlib import Path

from svgpathtools import Arc, CubicBezier, Line, QuadraticBezier, svg2paths
from shapely.geometry import LineString, box
from shapely.geometry.polygon import orient
from shapely.ops import unary_union

ROOT = Path(__file__).resolve().parent.parent
ICONS = {
    "person": "user", "add": "plus", "close": "x", "back": "chevron-left",
    "login": "log-in", "refresh": "refresh-cw", "copy": "copy", "trash": "trash-2",
    "network": "globe", "check": "check", "key": "key", "browser": "external-link",
    "grid": "grid", "details": "more-horizontal", "store": "shopping-cart",
}


def point(value):
    return f"point({value.real:.6f}f,{value.imag:.6f}f)"


def login_geometry(paths):



    strokes = []
    for path in paths:
        for subpath in path.continuous_subpaths():
            points = [(subpath.start.real, subpath.start.imag)]
            for segment in subpath:
                count = 1 if isinstance(segment, Line) else max(1, math.ceil(segment.length() / .25))
                for i in range(1, count + 1):
                    p = segment.point(i / count)
                    points.append((p.real, p.imag))
            strokes.append(LineString(points).buffer(1, quad_segs=8, cap_style="round", join_style="round"))
    return unary_union(strokes)


def login_mask():


    paths, _ = svg2paths(str(ROOT / "assets/icons/feather/log-in.svg"))
    geometry = login_geometry(paths)
    side = 128
    step = 24 / side
    pixels = []
    for y in range(side):
        for x in range(side):
            cell = box(x*step, y*step, (x+1)*step, (y+1)*step)
            coverage = geometry.intersection(cell).area / (step*step)
            pixels.append(min(255, max(0, round(255*coverage))))
    lines = [
        "inline constexpr unsigned char account_login_mask[128 * 128]{",
    ]
    for start in range(0, len(pixels), 32):
        lines.append("    " + ",".join(str(p) for p in pixels[start:start+32]) + ",")
    return "\n".join(lines + ["};", ""])


def login_outline(paths):
    outlines = login_geometry(paths)
    polygons = [outlines] if outlines.geom_type == "Polygon" else list(outlines.geoms)
    lines = ["        if (size >= 12.0f) {"]
    for polygon in sorted(polygons, key=lambda p: p.bounds):
        if not polygon.is_valid or polygon.interiors:
            raise ValueError("Login outline must have valid, hole-free contours")

        for x, y in list(orient(polygon, sign=1).exterior.coords)[:-1]:
            lines.append(f"            draw->PathLineTo({point(complex(x, y))});")
        lines.append("            draw->PathFillConcave(ink);")
    lines += ["            break;", "        }"]
    return lines


def generate():
    lines = [
        "inline void account_icon_paths(ImDrawList* draw, AccountIcon icon, float size, ImU32 ink) {",
        "    const float k = size / 24.0f;",
        "    const float thickness = std::max(1.0f,2*k);",
        "    const float radius = thickness*.5f;",
        "    const int cap_segments = std::max(12,static_cast<int>(std::ceil(",
        "        IM_PI/std::acos(1-std::min(.1f/radius,1.0f)))));",
        "    const auto point = [&](float x, float y) { return ImVec2(x*k,y*k); };",
        "    const auto stroke = [&](bool closed) {",
        "        const ImVec2 first = draw->_Path.front(), last = draw->_Path.back();",
        "        if (closed && first.x == last.x && first.y == last.y) draw->_Path.pop_back();",
        "        draw->PathStroke(ink,closed ? ImDrawFlags_Closed : ImDrawFlags_None,thickness);",
        "        if (!closed) {",
        "            draw->AddCircleFilled(first,radius,ink,cap_segments);",
        "            draw->AddCircleFilled(last,radius,ink,cap_segments);",
        "        }",
        "    };",
        "    switch (icon) {",
        "    case AccountIcon::none: break;",
    ]
    for name, source in ICONS.items():
        paths, _ = svg2paths(str(ROOT / "assets/icons/feather" / f"{source}.svg"))
        lines.append(f"    case AccountIcon::{name}:")
        if name == "login":
            lines += login_outline(paths)
        for path in paths:
            for subpath in path.continuous_subpaths():
                lines.append(f"        draw->PathLineTo({point(subpath.start)});")
                for segment in subpath:
                    if isinstance(segment, Arc):


                        curves = segment.as_cubic_curves(max(1, math.ceil(abs(segment.delta) / 45)))
                    elif isinstance(segment, QuadraticBezier):
                        curves = [CubicBezier(segment.start,
                            segment.start + (segment.control-segment.start)*2/3,
                            segment.end + (segment.control-segment.end)*2/3, segment.end)]
                    else:
                        curves = [segment]
                    for curve in curves:
                        if isinstance(curve, Line):
                            lines.append(f"        draw->PathLineTo({point(curve.end)});")
                        elif isinstance(curve, CubicBezier):
                            lines.append("        draw->PathBezierCubicCurveTo(" +
                                ",".join(point(p) for p in (curve.control1, curve.control2, curve.end)) + ");")
                        else:
                            raise ValueError(f"Unsupported SVG segment: {type(curve)}")
                lines.append(f"        stroke({'true' if subpath.isclosed() else 'false'});")
        lines.append("        break;")
    lines += ["    }", "}", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    outputs = {
        ROOT / "src/ui/account_icon_paths.inc": generate(),
        ROOT / "src/ui/account_login_mask.inc": login_mask(),
    }
    for target, result in outputs.items():
        if args.check:
            if not target.exists() or target.read_text() != result:
                raise SystemExit(f"{target.name} is stale; regenerate account icons.")
        else:
            target.write_text(result)
            print(f"Generated {target.relative_to(ROOT)}.")
    if args.check:
        print(f"Feather paths match all {len(ICONS)} vendored SVGs; login coverage mask matches.")


if __name__ == "__main__":
    main()

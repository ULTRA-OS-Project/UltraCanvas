"""Writes ultraai_pool/web/world.svg, the land the map page draws.

    npm pack world-atlas@2.0.2 && tar xzf world-atlas-2.0.2.tgz
    python3 tools/make_world.py package/land-110m.json ultraai_pool/web/world.svg

The shapes are Natural Earth's 1:110m land (public domain) as packaged by
world-atlas (ISC). The projection is Equal Earth: every country has its true
share of the area, where Mercator draws Africa smaller than Greenland is
wide. map.js places the marks with the same formula and the same size."""

import json
import math
import sys

WIDTH, SOUTH = 1000.0, -58.0
A = (1.340264, -0.081106, 0.000893, 0.003796)


def project(lon: float, lat: float) -> tuple[float, float]:
    t = math.asin(math.sqrt(3) / 2 * math.sin(math.radians(lat)))
    x = 2 * math.sqrt(3) * math.radians(lon) * math.cos(t) / (3 * (9 * A[3] * t ** 8 + 7 * A[2] * t ** 6 + 3 * A[1] * t ** 2 + A[0]))
    y = A[3] * t ** 9 + A[2] * t ** 7 + A[1] * t ** 3 + A[0] * t
    return x, y


HALF = project(180, 0)[0]
TOP = project(0, 84)[1]
SCALE = WIDTH / (2 * HALF)
HEIGHT = round((TOP - project(0, SOUTH)[1]) * SCALE)


def main(source: str, target: str) -> None:
    atlas = json.load(open(source, encoding="utf-8"))
    sx, sy = atlas["transform"]["scale"]
    tx, ty = atlas["transform"]["translate"]
    arcs = []
    for arc in atlas["arcs"]:
        x = y = 0
        points = []
        for dx, dy in arc:
            x, y = x + dx, y + dy
            points.append((x * sx + tx, y * sy + ty))
        arcs.append(points)
    paths = []
    for geometry in atlas["objects"]["land"]["geometries"]:
        for polygon in geometry["arcs"]:
            for ring in polygon:
                line = []
                for index in ring:
                    piece = arcs[index] if index >= 0 else arcs[~index][::-1]
                    line += piece[1:] if line else piece
                if max(lat for _, lat in line) < -60:
                    continue                 # Antarctica
                # A shape over the date line (Fiji, the east of Siberia) goes on
                # past 180 degrees and is drawn at both edges, cut off there.
                turn, before, whole = 0, None, []
                for lon, lat in line:
                    if before is not None and abs(lon - before) > 180:
                        turn += 360 if lon < before else -360
                    before = lon
                    whole.append((lon + turn, lat))
                for shift in (-360, 0, 360):
                    if not any(-180 < lon + shift < 180 for lon, _ in whole):
                        continue
                    drawn, last = [], None
                    for lon, lat in whole:
                        px, py = project(min(180, max(-180, lon + shift)), lat)
                        at = (round((px + HALF) * SCALE, 1), round((TOP - py) * SCALE, 1))
                        if at != last:
                            drawn.append(f"{at[0]:g},{at[1]:g}")
                            last = at
                    if len(drawn) > 2:
                        paths.append("M" + "L".join(drawn) + "Z")
    with open(target, "w", encoding="utf-8") as out:
        out.write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {WIDTH:g} {HEIGHT}">'
                  f'<path id="land" d="{"".join(paths)}"/></svg>\n')
    print(f"{target}: 0 0 {WIDTH:g} {HEIGHT}, top {TOP:.6f}, scale {SCALE:.6f}")


if __name__ == "__main__":
    main(*sys.argv[1:3])

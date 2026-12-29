from __future__ import annotations

"""
Tool to randomly place points in the areas of an image filled with target color
Output is a transparent tga of the source size with only the placed points
Target color is taken from the pixel at -x -y
Example: python png_place_points.py -s tmp/test_p.png -x 10 -y 10 -c 0x0000FF -R 4 -rmin 5 -rmax 10 -o tmp/test_points.tga
"""

import argparse
import os
import random

from PIL import Image


def disc(radius):
    side = range(-radius, radius + 1)
    return [(dx, dy, dx * dx + dy * dy) for dy in side for dx in side if dx * dx + dy * dy <= radius * radius]


def around(i, offsets, w, h):
    x, y = i % w, i // w
    for dx, dy, d2 in offsets:
        if 0 <= x + dx < w and 0 <= y + dy < h:
            yield i + dy * w + dx, d2


def find_free(pixels, target, color, border, w, h):
    free = [p == target for p in pixels]
    foreign = [p != target and p != color for p in pixels]
    neighbours = [(dx, dy, 0) for dx in (-1, 0, 1) for dy in (-1, 0, 1)]
    offsets = [o for o in disc(border) if o[2] < border * border]
    for i, is_foreign in enumerate(foreign):
        if is_foreign and not all(foreign[n] for n, _ in around(i, neighbours, w, h)):
            for n, _ in around(i, offsets, w, h):
                free[n] = False
    return free


def place_points(free, existing, rmin, rmax, w, h):
    offsets = disc(rmax)
    frontier = []
    queued = [False] * len(free)
    points = []

    def occupy(point):
        r2 = random.uniform(rmin, rmax) ** 2
        free[point] = False
        for n, d2 in around(point, offsets, w, h):
            if d2 < r2:
                free[n] = False
            elif free[n] and not queued[n]:
                queued[n] = True
                frontier.append(n)

    for point in existing:
        occupy(point)

    seeds = [i for i, is_free in enumerate(free) if is_free]
    random.shuffle(seeds)
    while frontier or seeds:
        if frontier:
            k = random.randrange(len(frontier))
            frontier[k], frontier[-1] = frontier[-1], frontier[k]
            point = frontier.pop()
        else:
            point = seeds.pop()
        if free[point]:
            points.append(point)
            occupy(point)
    return points


def main():
    parser = argparse.ArgumentParser(description="Randomly place points in areas of target color")
    parser.add_argument("-s", required=True, help="source image")
    parser.add_argument("-x", type=int, required=True, help="x of the pixel with target color")
    parser.add_argument("-y", type=int, required=True, help="y of the pixel with target color")
    parser.add_argument("-c", type=lambda s: int(s, 16), required=True, help="points color, 0xBBGGRR")
    parser.add_argument("-R", type=int, required=True, help="min distance to pixels of other colors")
    parser.add_argument("-rmin", type=int, required=True, help="min distance between points")
    parser.add_argument("-rmax", type=int, required=True, help="max distance between points")
    parser.add_argument("-o", help="output tga, default is <source>_points.tga")
    args = parser.parse_args()
    if not 0 < args.rmin <= args.rmax:
        parser.error("0 < rmin <= rmax is required")

    image = Image.open(args.s).convert("RGBA")
    w, h = image.size
    if not (0 <= args.x < w and 0 <= args.y < h):
        parser.error(f"-x -y is outside of the image {w}x{h}")

    pixels = list(image.getdata())
    target = pixels[args.y * w + args.x]
    color = (args.c & 255, args.c >> 8 & 255, args.c >> 16 & 255, 255)
    if color == target:
        parser.error("points color is the same as target color")

    free = find_free(pixels, target, color, args.R, w, h)
    existing = [i for i, p in enumerate(pixels) if p == color]
    points = place_points(free, existing, args.rmin, args.rmax, w, h)

    output = args.o or os.path.splitext(args.s)[0] + "_points.tga"
    result = Image.new("RGBA", (w, h))
    for i in points:
        result.putpixel((i % w, i // w), color)
    result.save(output, "TGA")
    print(f"Placed {len(points)} points, saved {output}")


if __name__ == "__main__":
    main()

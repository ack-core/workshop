from __future__ import annotations

"""
Tool to paint edges between two colors of an image using a transition pattern
Pattern top-left pixel is the color of one side, bottom-left pixel is the color of another side
Example: python png_edge_pattern.py -s tmp/test.png -p tmp/strip.png -d 4
"""

import argparse
import math
import os
import random

from PIL import Image


def load_pixels(path):
    image = Image.open(path).convert("RGBA")
    return image.size, list(image.getdata())


def rgb_distance_sq(c1, c2):
    return sum((a - b) ** 2 for a, b in zip(c1[:3], c2[:3]))


def classify(pixels, top, bottom):
    cache = {}
    result = []
    for p in pixels:
        if p not in cache:
            cache[p] = rgb_distance_sq(p, top) <= rgb_distance_sq(p, bottom)
        result.append(cache[p])
    return result


def trace_contours(mask, w, h):
    links = {}

    def link(p0, p1):
        links.setdefault(p0, []).append(p1)
        links.setdefault(p1, []).append(p0)

    for y in range(h - 1):
        row, below = y * w, (y + 1) * w
        for x in range(w - 1):
            a, b, c, d = mask[row + x], mask[row + x + 1], mask[below + x + 1], mask[below + x]
            if a == b == c == d:
                continue
            top, right, bottom, left = (2 * x + 1, 2 * y), (2 * x + 2, 2 * y + 1), (2 * x + 1, 2 * y + 2), (2 * x, 2 * y + 1)
            edges = [e for e, mixed in ((top, a != b), (right, b != c), (bottom, c != d), (left, d != a)) if mixed]
            if len(edges) == 2:
                link(*edges)
            elif a:
                link(top, right)
                link(bottom, left)
            else:
                link(top, left)
                link(right, bottom)

    contours = []
    visited = set()
    starts = [p for p, n in links.items() if len(n) == 1] + list(links)
    for start in starts:
        if start in visited:
            continue
        chain = [start]
        visited.add(start)
        while True:
            nxt = [n for n in links[chain[-1]] if n not in visited]
            if not nxt:
                break
            chain.append(nxt[0])
            visited.add(nxt[0])
        if len(chain) > 1:
            contours.append(chain)
    return contours


def orient(chain, mask, w, h):
    (x0, y0), (x1, y1) = chain[0], chain[1]
    sx = min(max(round((x0 + x1) / 4 - (y1 - y0) / 2), 0), w - 1)
    sy = min(max(round((y0 + y1) / 4 + (x1 - x0) / 2), 0), h - 1)
    return chain[::-1] if mask[sy * w + sx] else chain


def main():
    parser = argparse.ArgumentParser(description="Paint edge between two colors with a pattern")
    parser.add_argument("-s", required=True, help="image with the form")
    parser.add_argument("-p", required=True, help="image with the pattern")
    parser.add_argument("-d", type=int, default=1, help="amount of pattern parts")
    parser.add_argument("-o", help="output image, default <source>_edge.png")
    args = parser.parse_args()

    (w, h), source = load_pixels(args.s)
    (pw, ph), pattern = load_pixels(args.p)
    top, bottom = pattern[0], pattern[(ph - 1) * pw]
    mask = classify(source, top, bottom)
    offset = ph / 2
    radius = math.ceil(offset)
    part = pw / args.d

    best = [radius * radius + 1.0] * (w * h)
    column = [0] * (w * h)
    for chain in trace_contours(mask, w, h):
        chain = orient(chain, mask, w, h)
        length = 0.0
        parts = []
        prev = chain[0]
        for px, py in chain:
            length += math.hypot(px - prev[0], py - prev[1]) / 2
            prev = (px, py)
            segment = int(length / part)
            while len(parts) <= segment:
                parts.append(random.randrange(args.d))
            col = min(int(parts[segment] * part + length - segment * part), pw - 1)
            cx, cy = px / 2, py / 2
            for y in range(max(math.ceil(cy - radius), 0), min(math.floor(cy + radius), h - 1) + 1):
                dy2 = (y - cy) ** 2
                for x in range(max(math.ceil(cx - radius), 0), min(math.floor(cx + radius), w - 1) + 1):
                    d2 = (x - cx) ** 2 + dy2
                    i = y * w + x
                    if d2 < best[i]:
                        best[i] = d2
                        column[i] = col

    result = []
    for i, is_top in enumerate(mask):
        if source[i] != top and source[i] != bottom:
            result.append(source[i])
            continue
        if best[i] > radius * radius:
            result.append(top if is_top else bottom)
            continue
        dist = math.sqrt(best[i])
        row = min(max(math.floor(offset - dist if is_top else offset + dist), 0), ph - 1)
        result.append(pattern[row * pw + column[i]])

    output = args.o or os.path.splitext(args.s)[0] + "_edge.png"
    image = Image.new("RGBA", (w, h))
    image.putdata(result)
    image.save(output)
    print(f"Saved {output}")


if __name__ == "__main__":
    main()

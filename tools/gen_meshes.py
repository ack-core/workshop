from __future__ import annotations

"""
Tool to generate optimized meshes from *.vox 
Format:
4 bytes  - 'VOX '
1 uint32 - 127 (0x7f)
1 uint32 - flags (0x0)
6 int16  - bounds of non-empty voxels (min x, y, z inclusive, max x, y, z exclusive)
1 int32  - N
N uint8  - description as string + zero at the end
1 int32  - F - frame count
F frame  - Frame data

Frame format:
1 int32  - V - voxel count
V voxel  - Voxel data

Voxel format:
3 int16  - position x, y, z
1 uint8  - palette color index
1 uint8  - visible faces mask (6 bits)
3 uint8  - size (1, 1, 1)
1 uint8  - reserved (0)
"""

import os
import argparse
import struct
import re
import itertools
from pathlib import Path

VOX_READ_MAIN = 20
VOX_READ_CHUNK_HEADER = 4

class Voxel:
    def __init__(self):
        self.exist = False
        self.color = 0
        self.mask = 0
        self.scale = [1, 1, 1]

def optimize(data: [(int, int, int, int)], sx: int, sy: int, sz: int, opt: int) -> (int, bytes):
    output = bytearray()
    matrix = [[[Voxel() for i in range(0, sz + 2)] for i in range(0, sy + 2)] for i in range(0, sx + 2)]
    for v in data:
        e = matrix[v[0] + 1][v[1] + 1][v[2] + 1]
        e.exist = True
        e.color = v[3]
        e.mask = 0b111111

    if opt >= 1:
        for x in range(1, sx + 1):
            for y in range(1, sy + 1):
                for z in range(1, sz + 1):
                    e = matrix[x][y][z]
                    if e.exist:
                        if matrix[x][y][z - 1].exist:
                            e.mask &= 0b111110
                        if matrix[x - 1][y][z].exist:
                            e.mask &= 0b111101
                        if matrix[x][y - 1][z].exist:
                            e.mask &= 0b111011
                        if matrix[x][y][z + 1].exist:
                            e.mask &= 0b110111
                        if matrix[x + 1][y][z].exist:
                            e.mask &= 0b101111
                        if matrix[x][y + 1][z].exist:
                            e.mask &= 0b011111

        for x in range(1, sx + 1):
            for y in range(1, sy + 1):
                for z in range(1, sz + 1):
                    e = matrix[x][y][z]
                    e.exist = e.mask != 0

    if opt >= 2:
        faces = [(0b000001, 2, 0), (0b000010, 0, 0), (0b000100, 1, 0), (0b001000, 2, 1), (0b010000, 0, 1), (0b100000, 1, 1)]

        def box(x: int, y: int, z: int, s: [int]) -> [((int, int, int), Voxel)]:
            return [(o, matrix[x + o[0]][y + o[1]][z + o[2]]) for o in itertools.product(*map(range, s))]

        def fits(cells: [((int, int, int), Voxel)], s: [int], color: int) -> bool:
            if not all(v.exist and v.color == color for _, v in cells):
                return False
            return all(len({v.mask & bit for o, v in cells if o[axis] == side * (s[axis] - 1)}) == 1 for bit, axis, side in faces)

        for x in range(1, sx + 1):
            for y in range(1, sy + 1):
                for z in range(1, sz + 1):
                    e = matrix[x][y][z]
                    if not e.exist:
                        continue
                    for a in range(3):
                        while e.scale[a] < 255:
                            e.scale[a] += 1
                            if not fits(box(x, y, z, e.scale), e.scale, e.color):
                                e.scale[a] -= 1
                                break
                    for _, v in box(x, y, z, e.scale):
                        e.mask |= v.mask
                        v.exist = False
                    e.exist = True

    count = 0
    for x in range(1, sx + 1):
        for y in range(1, sy + 1):
            for z in range(1, sz + 1):
                e = matrix[x][y][z]
                if e.exist:
                    voxel = struct.pack("<hhhBBBBBB", x - 1, y - 1, z - 1, e.color, e.mask, *e.scale, 0)
                    output += voxel
                    count = count + 1

    return count, output

def make_vxm_data(src: str, opt: int):
    with open(src, mode="rb") as src_file:
        src_file.read(VOX_READ_MAIN)
        current_offset = src_file.tell()
        frame_count = 1

        if src_file.read(VOX_READ_CHUNK_HEADER) == b'PACK':
            data = src_file.read(12)
            frame_count = struct.unpack("<i", data[8:12])[0]
        else:
            src_file.seek(current_offset)

        mx, my, mz = (0, 0, 0)

        frame_size = [0] * frame_count
        frame_data = [b''] * frame_count
        frame_bounds = [(0, 0, 0)] * frame_count

        for i in range(0, frame_count):
            if src_file.read(VOX_READ_CHUNK_HEADER) == b'SIZE':
                data = src_file.read(20)
                sz, sx, sy = struct.unpack("<iii", data[8:20])

                mx = sx if sx > mx else mx
                my = sy if sy > my else my
                mz = sz if sz > mz else mz

                if src_file.read(VOX_READ_CHUNK_HEADER) == b'XYZI':
                    data = src_file.read(12)
                    frame_size[i] = struct.unpack("<i", data[8:])[0]
                    frame_data[i] = src_file.read(frame_size[i] * 4)
                    frame_bounds[i] = (sx, sy, sz)
                else:
                    print("------ Error: '{}' has no 'XYZI' block".format(src))
                    return [], None
            else:
                print("------ Error: '{}' has no 'SIZE' block".format(src))
                return [], None

        result = []
        bmin = [mx, my, mz]
        bmax = [0, 0, 0]
        for i in range(0, frame_count):
            voxels = [tuple(frame_data[i][c * 4:c * 4 + 4]) for c in range(0, frame_size[i])]
            voxels = [(e[1], e[2], e[0], 7 - (256 - e[3]) % 8 + ((256 - e[3]) // 8) * 8) for e in voxels]
            for v in voxels:
                bmin = [min(bmin[k], v[k]) for k in range(3)]
                bmax = [max(bmax[k], v[k] + 1) for k in range(3)]
            count, data = optimize(voxels, frame_bounds[i][0], frame_bounds[i][1], frame_bounds[i][2], opt)
            result.append((count, data))

        return result, (*bmin, *bmax)
    return [], None

def convert_vox(src: str, cfg: str, dst: str, opt: int):
    print("---- ", src)
    cfgstring = ""
    try:
        with open(cfg, "r", encoding="utf-8") as cfg_file:
            cfgstring = cfg_file.read()
    except OSError as e:
        pass
    
    os.makedirs(os.path.dirname(dst), exist_ok=True)


    vxm_data, bounds = make_vxm_data(src, opt)
    if vxm_data:
        with open(dst, mode="wb") as dst_file:
            frame_count = len(vxm_data)

            dst_file.write(b'VOX \x7f\0\0\0\0\0\0\0')
            dst_file.write(struct.pack("<hhhhhh", *bounds))

            # description
            dst_file.write(struct.pack("<i", len(cfgstring) + 1))
            dst_file.write(cfgstring.encode('utf-8') + b'\x00')

            dst_file.write(struct.pack("<i", frame_count))

            for i in range(0, frame_count):
                dst_file.write(struct.pack("<i", vxm_data[i][0]))
                dst_file.write(vxm_data[i][1])
    else:
        print("------ Error: empty vox data for ", src)

def main(src: str, dst: str, opt: int):
    src = Path(src).resolve()
    dst = Path(dst).resolve()

    for vox in src.rglob("*.vox"):
        fullpath_to = (dst / vox.relative_to(src)).with_suffix(".vxm").as_posix()
        fullpath_from = vox.as_posix()
        fullpath_cfg = fullpath_from.replace(".vox", ".txt")
        convert_vox(fullpath_from, fullpath_cfg, fullpath_to, opt)

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Tool to generate optimized meshes")
    parser.add_argument("-s", "--src", type=str, required=True, help="Directory containing *.vox")
    parser.add_argument("-d", "--dst", type=str, required=True, help="Directory to output")
    parser.add_argument("-o", "--opt", type=int, required=True, help="Optimization level 0-2")
    args = parser.parse_args()
    main(**vars(args))

#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause

# ---------------------------------------------------------------------------
# Open Asset Import Library (assimp)
#
# Copyright (c) 2006-2026, assimp team
# All rights reserved.
#
# Redistribution and use of this software in source and binary forms,
# with or without modification, are permitted provided that the
# following conditions are met:
#
# * Redistributions of source code must retain the above
#   copyright notice, this list of conditions and the
#   following disclaimer.
#
# * Redistributions in binary form must reproduce the above
#   copyright notice, this list of conditions and the
#   following disclaimer in the documentation and/or other
#   materials provided with the distribution.
#
# * Neither the name of the assimp team, nor the names of its
#   contributors may be used to endorse or promote products
#   derived from this software without specific prior
#   written permission of the assimp team.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
# "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
# LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
# A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
# OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
# SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
# LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
# DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
# THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
# (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
# OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
# ---------------------------------------------------------------------------

"""Generate the synthetic 3DS smoothing regression fixtures.

Run this file to regenerate the fixtures, or pass --check to verify that the
checked-in binaries exactly match. Only the Python standard library is needed.
"""

import argparse
import itertools
import struct
from pathlib import Path


def chunk(tag, data):
    return struct.pack("<HI", tag, len(data) + 6) + data


def counted_vectors(tag, vectors, width):
    data = struct.pack("<H", len(vectors))
    data += b"".join(struct.pack("<" + "f" * width, *vector) for vector in vectors)
    return chunk(tag, data)


def mesh(name, vertices, faces, masks=None, uvs=None, face_flags=7):
    # The face word contains edge visibility flags, separate from the masks.
    # Preserve the original fixture values: 7 for the hinges and UV strips,
    # and 0 for the mask permutations. The importer skips this word.
    if uvs is not None and len(uvs) != len(vertices):
        raise ValueError("Each source vertex must have one UV coordinate pair")
    for face in faces:
        if len(face) != 3:
            raise ValueError("3DS faces must have three vertex indices")
        if any(not 0 <= index < len(vertices) for index in face):
            raise ValueError("Face index outside source vertex array")

    vertex_data = counted_vectors(0x4110, vertices, 3)
    uv_data = counted_vectors(0x4140, uvs, 2) if uvs is not None else b""
    face_data = struct.pack("<H", len(faces))
    face_data += b"".join(
        struct.pack("<HHHH", *face, face_flags) for face in faces
    )
    if masks is not None:
        if len(masks) != len(faces):
            raise ValueError("Each face must have one smoothing mask")
        face_data += chunk(0x4150, struct.pack("<" + "I" * len(masks), *masks))
    triangles = chunk(0x4120, face_data)
    geometry = chunk(0x4100, vertex_data + uv_data + triangles)
    return chunk(0x4000, name.encode("ascii") + b"\0" + geometry)


def scene(meshes):
    return chunk(0x4D4D, chunk(0x3D3D, b"".join(meshes)))


def smoothing_topology():
    # Three right-angle hinges. The first has duplicated positions and
    # disconnected indices, the second shares indices, and the third shares
    # indices but assigns disjoint smoothing groups.
    vertices = [
        (0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1),
        (0, 0, 0), (1, 0, 0),
        (3, 0, 0), (4, 0, 0), (3, 1, 0), (3, 0, 1),
        (6, 0, 0), (7, 0, 0), (6, 1, 0), (6, 0, 1),
    ]
    faces = [
        (0, 1, 2), (5, 4, 3),
        (6, 7, 8), (7, 6, 9),
        (10, 11, 12), (11, 10, 13),
    ]
    return scene([mesh("hinges", vertices, faces, masks=[1, 1, 1, 1, 1, 2])])


def smoothing_uv_seam():
    # Explicit float32 coordinates of the original unit octagon, including
    # the tiny residuals from its original trigonometric calculation. Using
    # these values makes regeneration independent of platform libm rounding.
    diagonal = 0.7071067690849304
    ring = [
        (1.0, 0.0),
        (diagonal, diagonal),
        (6.123234262925839e-17, 1.0),
        (-diagonal, diagonal),
        (-1.0, 1.2246468525851679e-16),
        (-diagonal, -diagonal),
        (-1.8369701465288538e-16, -1.0),
        (diagonal, -diagonal),
        (1.0, 0.0),
    ]
    vertices = [(x, y, z) for x, y in ring for z in (0, 1)]
    uvs = [(i / 8, z) for i in range(9) for z in (0, 1)]
    faces = []
    for i in range(8):
        a = 2 * i
        faces.extend(((a, a + 2, a + 1), (a + 1, a + 2, a + 3)))
    return scene([
        mesh("grouped", vertices, faces, masks=[1] * 16, uvs=uvs),
        mesh("absent", vertices, faces, uvs=uvs),
        mesh("zero", vertices, faces, masks=[0] * 16, uvs=uvs),
    ])


def smoothing_group_masks():
    # Three triangles share only source vertex 0. Their unit face normals are
    # +Z, +Y, +X; the other source vertices have distinct positions.
    vertices = [
        (0, 0, 0),
        (1, 0, 0), (0, 1, 0),
        (0, 0, 2), (0.5, 0, 0),
        (0, 0.25, 0), (0, 0, 4),
    ]
    faces = [(0, 1, 2), (0, 3, 4), (0, 5, 6)]
    meshes = []
    # Lexicographic mask permutations are the order used by the GTest's
    # legacy-baseline expected normals.
    for base_masks in ((1, 2, 3), (0, 1, 2)):
        for masks in itertools.permutations(base_masks):
            name = "m" + "".join(str(mask) for mask in masks)
            meshes.append(mesh(name, vertices, faces, masks=masks, face_flags=0))
    return scene(meshes)


def smoothing_area_weights():
    # Two right-angle triangles share edge (0, 1), with the same mask.
    # Their unnormalized cross products are +Z and 3 * +Y, respectively.
    vertices = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 3)]
    faces = [(0, 1, 2), (1, 0, 3)]
    return scene([mesh("area_weights", vertices, faces, masks=[1, 1])])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="verify without writing")
    parser.add_argument(
        "--output-dir", type=Path, default=Path(__file__).resolve().parent,
        help="directory containing the fixtures",
    )
    args = parser.parse_args()

    fixtures = {
        "smoothing_topology.3ds": smoothing_topology(),
        "smoothing_uv_seam.3ds": smoothing_uv_seam(),
        "smoothing_group_masks.3ds": smoothing_group_masks(),
        "smoothing_area_weights.3ds": smoothing_area_weights(),
    }
    ok = True
    if not args.check:
        args.output_dir.mkdir(parents=True, exist_ok=True)
    for name, data in fixtures.items():
        path = args.output_dir / name
        if args.check:
            matches = path.is_file() and path.read_bytes() == data
            print(f"{name}: {'OK' if matches else 'missing or different'}")
            ok = ok and matches
        else:
            path.write_bytes(data)
            print(f"{name}: wrote {len(data)} bytes")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())


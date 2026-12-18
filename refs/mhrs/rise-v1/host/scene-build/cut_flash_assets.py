"""Bake the vertical landing and horizontal Sakura shell IAM cutouts."""
import struct

import numpy as np
from PIL import Image, ImageDraw

from iai_timeline_v2 import series
from import_rise_iai_fx import UvsFile
from import_rise_longsword_fx import read_dump, texture
from sacred_charge_assets import rgba


def build_cut_flashes(dump, output, descriptors, bindings, decode):
    emitters = sorted((p["ID"], descriptors[k]) for p, k in bindings if p["ID"] in (10100, 25011))
    if [epv for epv, _ in emitters] != [10100, 25011]:
        raise ValueError("Expected one cutout per flash EPV")
    uv_path, = {f["UVSequence"]["UVSPath"].lower() + ".7" for _, f in emitters}
    uv = UvsFile()
    uv.read(read_dump(dump, [uv_path])[uv_path], 7)
    pattern, = uv.sequences[0].patterns
    if len(pattern.cutout_uvs) != 8 or (pattern.left, pattern.top, pattern.right, pattern.bottom) != (0., 0., 1., 1.):
        raise ValueError("Unexpected flash cutout UVS")
    path = uv.textures[0].path.lower() + ".28"
    pixels = texture(read_dump(dump, [path])[path], decode).copy()
    height, width = pixels.shape[:2]
    mask = Image.new("1", (width, height))
    ImageDraw.Draw(mask).polygon([(u * width, v * height) for u, v in pattern.cutout_uvs], fill=1)
    pixels[~np.asarray(mask), 3] = 0

    records = []
    for epv, fields in emitters:
        shape = fields["TypeBillboard3D"]
        angle = shape["EdgeBlendRange"]  # Rotation occupies this slot in Rise's packed layout.
        life = fields["Life"]["VanishFrame"][0]
        if (fields["Life"]["VanishFrame"] != [13, 13] or fields["ParentOptions"]["ParticleUseLocal"] or
                not np.isclose(angle, np.pi / 2 if epv == 10100 else 0.) or not path.endswith("_iam.tex.28")):
            raise ValueError("Unexpected flash material or lifetime")
        color = rgba(shape["Color"])
        range_color = rgba(shape["ColorRange"])
        anim = fields["ScaleAnim"]
        keys = []
        for age in range(life):
            scalar = shape["Rotation"][1] + series(anim["SizeScalarAdd"][0], anim["SizeScalarCoef"][0], age)
            axes = [base + series(anim["Size" + axis + "Add"][0], anim["Size" + axis + "AddCoef"][0], age)
                    for axis, base in zip("XY", (shape["SizeScalar"][1], shape["SizeX"][1]))]
            key = np.zeros(24, dtype="<f4")
            # Preserve the signed zero crossing for subframe clipping in the host.
            key[0], key[5] = 100 * scalar * np.asarray(axes)
            key[8] = angle
            key[9:12] = range_color[:3]
            key[16:20] = (0., 0., 1., 1.)
            # Both material variants share the same GU exposure conversion.
            key[20:23] = color[:3]
            key[23] = (life - age) / life
            keys.append(key.tobytes())
        records.append(struct.pack("<4I", epv, 0, life, 2) + b"".join(keys))
    (output / "cut_flash.rgba").write_bytes(struct.pack("<2I", width, height) + pixels.tobytes())
    (output / "cut_flash.timeline").write_bytes(struct.pack("<4sI", b"SFL1", len(records)) + b"".join(records))
    print("Helm landing and Sakura shell: one original IAM cutout each, 13 frames")

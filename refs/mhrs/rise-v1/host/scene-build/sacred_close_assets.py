"""Bake the primary blade lights for Sacred Sheathe MOT161, EPV 150/2020–2021."""

import struct

import numpy as np
from PIL import Image, ImageDraw

from import_rise_iai_fx import UvsFile
from import_rise_longsword_fx import read_dump, texture
from sacred_charge_assets import BODY_QUAD, particle_keys, rgba


# EPV, normalized EFX index, material kind, delay, lifespan, UV resource.
# The 2021 group also contains #2, which spawns 16 secondary particles.
LAYERS = (
    (2020, 3, 1, 0, 31, "04_0004"),
    (2021, 1, 1, 4, 16, "04_0056"),
    (2021, 7, 2, 4, 6, "04_0012"),
    (2021, 6, 2, 4, 6, "04_0012"),
    (2021, 8, 1, 0, 6, "04_0058"),
    (2021, 5, 1, 0, 22, "04_0041"),
    (2021, 4, 1, 0, 7, "04_0051"),
)


def build_sacred_close(dump, output, descriptors, bindings, decode):
    entries = {(provider["ID"], key[1]): (provider, descriptors[key])
               for provider, key in bindings if provider["ID"] in (2020, 2021)}
    if set(entries) != {(group, index) for group, index, *_ in LAYERS} | {(2021, 2)}:
        raise ValueError("Unexpected 0065 Sacred Sheathe closing emitters")
    uv_paths = {}
    selected = []
    for group, index, kind, birth, life, stem in LAYERS:
        provider, fields = entries[group, index]
        spawn, uv = fields["Spawn"], fields["UVSequence"]
        parent = fields["ParentOptions"]
        shape = fields["TypeBillboard3D"]
        sx, sy, sz = [provider["Scale"][axis] for axis in "xyz"]
        origin = [provider["Offset"][axis] for axis in "xyz"]
        shader = "Billboard3DCutout" if kind == 1 else "Billboard3D"
        if (provider["JointName"] != "_j001" or provider["RelationChildId"] != 30 or
                provider["RelationType"] != int(group == 2020) or provider["RelationMotionSpeed"] or
                provider["EndType"] != 1 or provider["DelayFrame"] != 0. or provider["PlaySpeed"] != 1. or
                (sx, sy, sz) != (4., 4., 4.) or not np.allclose(origin, (0., 0., .2)) or
                fields["Life"]["Flags"] != int(group == 2020) or
                parent["ParticleUseLocal"] != int(index != 5) or shape["ParticleIgnoreScale"] or
                spawn["SpawnNum"] != [1, 1] or spawn["LoopNum"] != [1, 0] or
                spawn["EmitterDelayFrame"] != [birth, birth] or
                not fields["EffectShader"]["shaderPath"].endswith(f"/{shader}.vsdf")):
            raise ValueError(f"Unexpected Sacred Sheathe closing emitter {group}/{index}")
        path = uv["UVSPath"].lower() + ".7"
        flags = {1: 257, 6: 257, 7: 277}.get(index, 1)
        if path != f"vfx/mtu/tex_0004_cm_{stem}.uvs.7" or uv["PatternNo"] != [0, 1] or uv["Flags"] != flags:
            raise ValueError(f"Unexpected Sacred Sheathe closing UV layout {group}/{index}")
        uv_paths[path] = kind == 1
        selected.append((group, index, kind, birth, life, fields, path))

    images = {}
    for path, data in read_dump(dump, sorted(uv_paths)).items():
        uvs = UvsFile()
        uvs.read(data, 7)
        if len(uvs.textures) != 1 or len(uvs.sequences) != 1 or len(uvs.sequences[0].patterns) != 1:
            raise ValueError(f"Expected a single-frame Sacred Sheathe closing texture {path}")
        pattern, = uvs.sequences[0].patterns
        tex = uvs.textures[0].path.lower() + ".28"
        pixels = texture(read_dump(dump, [tex])[tex], decode).copy()
        if uv_paths[path]:
            height, width = pixels.shape[:2]
            coverage = Image.new("1", (width, height))
            ImageDraw.Draw(coverage).polygon(
                [(round(u * width), round(v * height)) for u, v in pattern.cutout_uvs], fill=1)
            pixels[~np.asarray(coverage, dtype=bool)] = 0
        images[path] = pixels, pattern

    width = max(pixels.shape[1] for pixels, _ in images.values())
    height = sum(pixels.shape[0] for pixels, _ in images.values())
    atlas = np.zeros((height, width, 4), dtype=np.uint8)
    bounds = {}
    top = 0
    for path, (pixels, pattern) in images.items():
        h, w = pixels.shape[:2]
        atlas[top:top + h, :w] = pixels
        bounds[path] = np.array((pattern.left * w / width, (top + pattern.top * h) / height,
                                 (pattern.right - pattern.left) * w / width,
                                 (pattern.bottom - pattern.top) * h / height))
        top += h

    records = []
    for group, index, kind, birth, duration, fields, path in selected:
        rect = bounds[path].copy()
        if index == 7:
            # The source UV flags are identical to 50/201's mirrored #6.
            rect[0] += rect[2]
            rect[2] = -rect[2]
        shape = fields["TypeBillboard3D"]
        life, keys = particle_keys(fields, BODY_QUAD, np.random.default_rng(group * 16 + index),
                                   rgba(shape["Color"]), lambda _: rect)
        if life != duration:
            raise ValueError(f"Unexpected Sacred Sheathe closing lifetime {group}/{index}")
        values = np.frombuffer(keys, "<f4").reshape(life, 24).copy()
        material = fields["ShaderSettings"]
        values[:, 2] = material["Saturation"]
        values[:, 3] = material["ColorBrightness"]
        values[:, 4] = material["LayerNegative"]
        values[:, 6] = fields["Life"]["Flags"]
        values[:, 7] = fields["UVSequence"]["Flags"]
        values[:, 9] = fields["ParentOptions"]["ParticleUseLocal"]
        values[:, 10:12] = shape["Offset"]
        values[:, [0, 5, 12, 13, 14]] *= 4.
        # The host applies the independent 0.20 m provider Z offset to _j001.
        depth = [100 * fields["FadeByDepth"][name] for name in ("NearStart", "NearEnd", "FarStart", "FarEnd")]
        records.append(struct.pack("<4I4f", group, birth, life, kind | index << 8, *depth) + values.tobytes())

    (output / "sacred_close.rgba").write_bytes(struct.pack("<2I", width, height) + atlas.tobytes())
    (output / "sacred_close.timeline").write_bytes(struct.pack("<4sI", b"SCL2", len(records)) + b"".join(records))
    print("Sacred Sheathe close: one 2020 and six 2021 blade lights")

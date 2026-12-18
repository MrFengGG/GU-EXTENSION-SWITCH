"""Bake the two main 0502 Cutout lights from Sunbreak Aiki EPV 100/360."""

import struct

import numpy as np
from PIL import Image, ImageDraw

from import_rise_iai_fx import UvsFile
from import_rise_longsword_fx import read_dump, texture
from sacred_charge_assets import BODY_QUAD, particle_keys, rgba


GROUP = 30360
LAYERS = ((1, "04_0063", 1), (2, "04_0051", 553))


def build_aiki_success(dump, output, descriptors, bindings, decode):
    entries = {key[1]: (p, descriptors[key]) for p, key in bindings if p["ID"] == GROUP}
    selected = []
    for index, stem, flags in LAYERS:
        provider, fields = entries[index]
        spawn, uv = fields["Spawn"], fields["UVSequence"]
        parent = fields["ParentOptions"]
        life = fields["Life"]
        path = uv["UVSPath"].lower() + ".7"
        if (provider["JointName"] != "Cog" or any(provider["Offset"].values()) or
                provider["DelayFrame"] != 0. or provider["PlaySpeed"] != 1. or provider["RelationMotionSpeed"] or
                provider["EndType"] != 1 or provider["ColorEnable"] or
                parent["ParticleUseLocal"] or any(parent["RelationRot"]) or
                any(fields["Transform3D"]["LocalPosition"]) or
                spawn["SpawnNum"] != [1, 1] or spawn["LoopNum"] != [1, 0] or spawn["EmitterDelayFrame"] != [0, 0] or
                life["AppearFrame"] != [0, 0] or life["KeepFrame"] != [6, 6] or life["VanishFrame"] != [0, 0] or
                not fields["EffectShader"]["shaderPath"].endswith("/Billboard3DCutout.vsdf") or
                path != f"vfx/mtu/tex_0004_cm_{stem}.uvs.7" or uv["PatternNo"] != [0, 1] or uv["Flags"] != flags):
            raise ValueError(f"Unexpected Aiki success light {index}")
        selected.append((index, fields, path))

    images = {}
    for path, raw in read_dump(dump, [path for _, _, path in selected]).items():
        uvs = UvsFile()
        uvs.read(raw, 7)
        if len(uvs.textures) != 1 or len(uvs.sequences) != 1 or len(uvs.sequences[0].patterns) != 1:
            raise ValueError(f"Expected a single-frame Aiki success UV layout {path}")
        pattern, = uvs.sequences[0].patterns
        tex = uvs.textures[0].path.lower() + ".28"
        pixels = texture(read_dump(dump, [tex])[tex], decode).copy()
        height, width = pixels.shape[:2]
        coverage = Image.new("1", (width, height))
        ImageDraw.Draw(coverage).polygon(
            [(round(u * width), round(v * height)) for u, v in pattern.cutout_uvs], fill=1)
        pixels[~np.asarray(coverage, dtype=bool)] = 0
        images[path] = pixels, pattern

    width = max(pixels.shape[1] for pixels, _ in images.values())
    height = sum(pixels.shape[0] for pixels, _ in images.values())
    atlas = np.zeros((height, width, 4), dtype=np.uint8)
    rects = {}
    top = 0
    for path, (pixels, pattern) in images.items():
        h, w = pixels.shape[:2]
        atlas[top:top + h, :w] = pixels
        rects[path] = (pattern.left * w / width, (top + pattern.top * h) / height,
                       (pattern.right - pattern.left) * w / width, (pattern.bottom - pattern.top) * h / height)
        top += h

    records = []
    for index, fields, path in selected:
        shape = fields["TypeBillboard3D"]
        material = fields["ShaderSettings"]
        life, keys = particle_keys(fields, BODY_QUAD, np.random.default_rng(GROUP + index),
                                   rgba(shape["Color"]), lambda _: rects[path])
        values = np.frombuffer(keys, "<f4").reshape(life, 24).copy()
        values[:, 2] = material["Saturation"]
        values[:, 3] = material["ColorBrightness"]
        values[:, 4] = material["LayerNegative"]
        values[:, 6] = shape["ColorRate"]
        values[:, 7] = fields["UVSequence"]["Flags"]
        depths = [100 * fields["FadeByDepth"][k] for k in ("NearStart", "NearEnd", "FarStart", "FarEnd")]
        records.append(struct.pack("<4I4f", GROUP, 0, life, 1 | index << 8, *depths) + values.tobytes())

    (output / "aiki_success.rgba").write_bytes(struct.pack("<2I", width, height) + atlas.tobytes())
    timeline = struct.pack("<4sI", b"AKL1", len(records)) + b"".join(records)
    (output / "aiki_success.timeline").write_bytes(timeline)
    print("Aiki success: two source Cutout lights, six frames from Cog")

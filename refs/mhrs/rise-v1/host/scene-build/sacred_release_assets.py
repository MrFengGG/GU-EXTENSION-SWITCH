"""Bake the three visible Sacred Sheathe release layers from EPV 150/2010–2012."""

import struct

import numpy as np
from PIL import Image, ImageDraw

from import_rise_iai_fx import UvsFile
from import_rise_longsword_fx import read_dump, texture
from sacred_charge_assets import BODY_QUAD, particle_keys, rgba


# The order within each group is core, refraction, afterglow. The EFX groups
# also contain a NoDraw entry, which source() already removes.
GROUPS = {
    2010: (29, 30, 31),
    2011: (26, 27, 28),
    2012: (11, 12, 23),
}
UV_ROOT = "vfx/mtu/tex_0004_cm_"
LAYERS = (
    (1, 6, "Billboard3DCutout", UV_ROOT + "04_0001.uvs.7", 1),
    (2, 6, "Billboard3DCutoutDi", UV_ROOT + "05_0052.uvs.7", 1),
    (1, 16, "Billboard3DCutout", UV_ROOT + "02_1100.uvs.7", 32),
)


def build_sacred_release(dump, output, descriptors, bindings, decode):
    entries = {(p["ID"], key[1]): (p, descriptors[key]) for p, key in bindings if p["ID"] in GROUPS}
    if set(entries) != {(group, raw) for group, indices in GROUPS.items() for raw in indices}:
        raise ValueError("Unexpected 0020 Sacred Sheathe release emitters")

    uv_files = read_dump(dump, [path for _, _, _, path, _ in LAYERS])
    images = {}
    for _, _, _, path, count in LAYERS:
        uvs = UvsFile()
        uvs.read(uv_files[path], 7)
        if len(uvs.textures) != 1 or len(uvs.sequences) != 1 or len(uvs.sequences[0].patterns) != count:
            raise ValueError(f"Unexpected Sacred Sheathe release UV layout {path}")
        patterns = uvs.sequences[0].patterns
        tex = uvs.textures[0].path.lower() + ".28"
        pixels = texture(read_dump(dump, [tex])[tex], decode).copy()
        height, width = pixels.shape[:2]
        coverage = Image.new("1", (width, height))
        draw = ImageDraw.Draw(coverage)
        for pattern in patterns:
            draw.polygon([(round(u * width), round(v * height)) for u, v in pattern.cutout_uvs], fill=1)
        pixels[~np.asarray(coverage, dtype=bool)] = 0
        images[path] = (pixels, patterns)

    width = max(pixels.shape[1] for pixels, _ in images.values())
    height = sum(pixels.shape[0] for pixels, _ in images.values())
    atlas = np.zeros((height, width, 4), dtype=np.uint8)
    bounds = {}
    top = 0
    for path, (pixels, patterns) in images.items():
        h, w = pixels.shape[:2]
        atlas[top:top + h, :w] = pixels
        bounds[path] = (top, w, h, patterns)
        top += h

    records = []
    for group, indices in GROUPS.items():
        for layer, (raw, (kind, duration, shader, path, count)) in enumerate(zip(indices, LAYERS)):
            provider, fields = entries[group, raw]
            spawn, uv = fields["Spawn"], fields["UVSequence"]
            if (provider["JointName"] != "Cog" or any(provider["Offset"].values()) or
                    provider["RelationMotionSpeed"] or provider["PlaySpeed"] != 1. or provider["EndType"] != 1 or
                    provider["DelayFrame"] != 0. or fields["ParentOptions"]["ParticleUseLocal"] or
                    spawn["SpawnNum"] != [1, 1] or spawn["LoopNum"] != [1, 0] or
                    spawn["EmitterDelayFrame"] != [0, 0] or
                    not fields["EffectShader"]["shaderPath"].endswith(f"/{shader}.vsdf") or
                    uv["UVSPath"].lower() + ".7" != path or uv["PatternNo"] != [0, count] or
                    uv["Flags"] != (17 if count == 32 else 1)):
                raise ValueError(f"Unexpected Sacred Sheathe release emitter {group}/{raw}")

            top, w, h, patterns = bounds[path]

            def rect(index):
                p = patterns[index % count]
                return (p.left * w / width, (top + p.top * h) / height,
                        (p.right - p.left) * w / width, (p.bottom - p.top) * h / height)

            shape = fields["TypeBillboard3D"]
            tint = rgba(shape["Color"])
            # Use the same source variation sample at each rank, including the
            # afterglow's random initial phase and angle. Keep the rank hue.
            life, keys = particle_keys(fields, BODY_QUAD, np.random.default_rng(2010 + layer), tint, rect)
            if life != duration:
                raise ValueError(f"Unexpected Sacred Sheathe release lifetime {group}/{raw}")
            if kind == 2:
                lens = fields["Distortion"]
                if lens["DistortionType"] != 1:
                    raise ValueError(f"Expected Type 1 Sacred Sheathe release refraction for {group}")
                values = np.frombuffer(keys, "<f4").reshape(life, 24).copy()
                values[:, 2] = lens["SpecularPower"]
                values[:, 3] = lens["Influence"]
                specular = rgba(lens["SpecularColor"])
                values[:, 20:23] = specular[:3] * 2. ** lens["SpecularIntensity"]
                keys = values.tobytes()
            depth = [100 * fields["FadeByDepth"][name] for name in ("NearStart", "NearEnd", "FarStart", "FarEnd")]
            birth = int(provider["DelayFrame"]) + spawn["EmitterDelayFrame"][0]
            records.append(struct.pack("<4I4f", group, birth, life, kind | layer << 8, *depth) + keys)

    (output / "sacred_release.rgba").write_bytes(struct.pack("<2I", width, height) + atlas.tobytes())
    timeline = struct.pack("<4sI", b"SRL1", len(records)) + b"".join(records)
    (output / "sacred_release.timeline").write_bytes(timeline)
    print("Sacred Sheathe release: three source layers for each of white, yellow, and red")

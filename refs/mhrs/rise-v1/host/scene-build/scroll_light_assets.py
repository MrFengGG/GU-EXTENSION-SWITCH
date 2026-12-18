"""Bake the visible Scroll Swap body layers from EPV 100/4500 and EFX 9900."""

import struct

import numpy as np
from PIL import Image, ImageDraw

from iai_timeline_v2 import series
from import_rise_iai_fx import UvsFile
from import_rise_longsword_fx import read_dump, texture
from sacred_charge_assets import rgba


# EFX array position, authored display ID, local delay, life, layout, UV stem.
# The Distortion entry at array position 3 is converted separately.
LAYERS = (
    (6, 6, 0, 30, "Cutout", "04_0001"),
    (4, 3, 8, 16, "Cutout", "04_0001"),
    (5, 5, 10, 6, "Pd", "04_0051"),
    (7, 7, 10, 38, "Cutout", "02_1100"),
)


def scroll_keys(fields, life, patterns, atlas_bounds, display_id):
    shape = fields["TypeBillboard3D"]
    material = fields["ShaderSettings"]
    anim = fields["ScaleAnim"]
    delay = fields.get("ScaleAnimDelayFrame", {}).get("frameDelay", 0)
    appear, fade = [fields["Life"][name][0] for name in ("AppearFrame", "VanishFrame")]
    uv = fields["UVSequence"]
    first, end = uv["PatternNo"]
    if not 0 <= first < end <= len(patterns) or uv["PlaySpeed"][0] != uv["PlaySpeed"][1]:
        raise ValueError("Unexpected Scroll Swap UV range")

    tint = rgba(shape["Color"])
    tint[:3] *= np.sqrt(shape["ColorRate"] * material["ColorBrightness"] / 16.)
    rng = np.random.default_rng(34500 + display_id)
    angle = shape["EdgeBlendRange"] + rng.uniform(-1., 1.) * shape["Rotation"][0]
    tail = display_id == 7
    if tail:
        if (first, end, uv["PlaySpeed"][0], uv["Flags"]) != (0, 32, .5, 41):
            raise ValueError("Unexpected Scroll Swap tail sequence")
        # Match the isolated source capture's sample within the authored range.
        angle = shape["EdgeBlendRange"]
    phase = 7 if tail else 0
    left, top, width, height = atlas_bounds
    keys = np.zeros((life, 24), dtype="<f4")
    keys[:, 2] = material["Saturation"]
    keys[:, 3] = material["ColorBrightness"]
    keys[:, 4] = material["LayerNegative"]
    keys[:, 6] = shape["ColorRate"]
    keys[:, 8] = angle
    # The host has the same +0.10 m Cog offset on its shared scroll anchor.
    keys[:, 12:15] = 100 * np.asarray(fields["Transform3D"]["LocalPosition"])
    keys[:, 20:24] = tint
    for age, key in enumerate(keys):
        t = max(0, age - delay)
        # The base sizes occupy the second float of Rotation, SizeScalar and
        # SizeX in this EFX schema, as in the F40 and Sacred converters.
        scalar = shape["Rotation"][1] + series(anim["SizeScalarAdd"][0], anim["SizeScalarCoef"][0], t)
        size_x = shape["SizeScalar"][1] + series(anim["SizeXAdd"][0], anim["SizeXAddCoef"][0], t)
        size_y = shape["SizeX"][1] + series(anim["SizeYAdd"][0], anim["SizeYAddCoef"][0], t)
        key[0] = 100 * max(0., scalar) * max(0., size_x)
        key[5] = 100 * max(0., scalar) * max(0., size_y)
        pattern = patterns[first + (phase + int(age * uv["PlaySpeed"][0])) % (end - first)]
        u0, u1 = pattern.left, pattern.right
        v0, v1 = pattern.top, pattern.bottom
        if tail:
            # Both axes are mirrored in the source sample used for calibration.
            u0, u1, v0, v1 = u1, u0, v1, v0
        key[16:20] = left + u0 * width, top + v0 * height, (u1 - u0) * width, (v1 - v0) * height
        key[23] *= min(1., (age + 1) / max(1, appear), (life - age) / max(1, fade))
    return keys.tobytes()


def build_scroll_light(dump, output, descriptors, bindings, decode):
    entries = {key[1]: (provider, descriptors[key]) for provider, key in bindings if provider["ID"] == 34500}
    layers = []
    uv_layouts = {}
    for index, display_id, delay, life, variant, stem in LAYERS:
        provider, fields = entries[index]
        parent = fields["ParentOptions"]
        spawn = fields["Spawn"]
        lifetime = fields["Life"]
        expected_spans = ((8, 0, 30) if display_id == 7 else (0, 0, life))
        if (provider["DelayFrame"] != 40. or provider["RelationChildId"] != 91 or
                not provider["RelationMotionSpeed"] or provider["PlaySpeed"] != 1. or
                parent["BoneName"] != "Cog" or not parent["ParticleUseLocal"] or
                spawn["SpawnNum"] != [1, 1] or spawn["LoopNum"] != [1, 0] or
                spawn["EmitterDelayFrame"] != [delay, delay] or
                any(lifetime[name] != [span, span] for name, span in
                    zip(("AppearFrame", "KeepFrame", "VanishFrame"), expected_spans)) or
                not fields["EffectShader"]["shaderPath"].endswith(f"Billboard3D{variant}.vsdf")):
            raise ValueError(f"Unexpected Scroll Swap body emitter {display_id}")
        uv_path = fields["UVSequence"]["UVSPath"].lower() + ".7"
        if not uv_path.endswith(f"_{stem}.uvs.7"):
            raise ValueError(f"Unexpected Scroll Swap body texture for {display_id}")
        uv_layouts[uv_path] = (variant == "Cutout", 32 if display_id == 7 else 1)
        layers.append((display_id, int(provider["DelayFrame"]) + delay, life, fields, uv_path))

    images = {}
    for path, raw in read_dump(dump, sorted(uv_layouts)).items():
        uvs = UvsFile()
        uvs.read(raw, 7)
        cutout, count = uv_layouts[path]
        if len(uvs.textures) != 1 or len(uvs.sequences) != 1 or len(uvs.sequences[0].patterns) != count:
            raise ValueError(f"Unexpected Scroll Swap UV layout {path}")
        patterns = uvs.sequences[0].patterns
        tex = uvs.textures[0].path.lower() + ".28"
        pixels = texture(read_dump(dump, [tex])[tex], decode).copy()
        if cutout:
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
    layouts = {}
    top = 0
    for path, (pixels, patterns) in images.items():
        h, w = pixels.shape[:2]
        atlas[top:top + h, :w] = pixels
        layouts[path] = (patterns, (0., top / height, w / width, h / height))
        top += h

    records = []
    for display_id, birth, life, fields, path in layers:
        depth = fields.get("FadeByDepth", {})
        distances = [100 * depth.get(k, 0.) for k in ("NearStart", "NearEnd", "FarStart", "FarEnd")]
        patterns, bounds = layouts[path]
        keys = scroll_keys(fields, life, patterns, bounds, display_id)
        records.append(struct.pack("<4I4f", 34500, birth, life, 1 | display_id << 8, *distances) + keys)
    (output / "scroll_light.rgba").write_bytes(struct.pack("<2I", width, height) + atlas.tobytes())
    (output / "scroll_light.timeline").write_bytes(struct.pack("<4sI", b"SCL1", len(records)) + b"".join(records))
    print("Scroll Swap 100/4500: four source body layers at F40, F48 and F50")

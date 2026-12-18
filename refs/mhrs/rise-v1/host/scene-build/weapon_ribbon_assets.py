"""Import the authored blade ribbons shared by the draw and sheath EPVs."""
import struct

import numpy as np

from iai_timeline_v2 import series
from import_rise_iai_fx import UvsFile
from import_rise_longsword_fx import read_dump, texture
from sacred_charge_assets import rgba


RIBBON_ENTRIES = (1, 3, 4, 8, 9)


def ribbon_particles(entry, fields, rect):
    shape = fields["TypeRibbonLength"]
    parent = fields["ParentOptions"]
    if (parent["BoneName"] != "_j100" or not parent["ParticleUseLocal"] or
            shape["ShapeDivision"] != 2 or shape["BasingPoint"] != [.5, .5] or
            [shape["Direction" + k][0] for k in "XYZ"] != [0., 0., 1.]):
        raise ValueError("Unexpected weapon ribbon attachment or shape")
    spawn = fields["Spawn"]
    life = fields["Life"]
    appear, hold, fade = (life[name][0] for name in ("AppearFrame", "KeepFrame", "VanishFrame"))
    duration = appear + hold + fade
    depth = fields["FadeByDepth"]
    distances = [100 * depth[k] for k in ("NearStart", "NearEnd", "FarStart", "FarEnd")]
    rng = np.random.default_rng(entry)
    emitter = fields.get("EmitterShape3D")
    velocity = fields.get("Velocity3D")
    speed = 0. if velocity is None else velocity["Speed"][0] * velocity["DirectionVectorZ"][0]
    damping = 1. if velocity is None else velocity["SpeedCoef"][0]
    anim = fields.get("ScaleAnim", {})
    blink = fields.get("Blink")
    cone = fields.get("FadeByAngle")
    color = rgba(shape["Color"])
    other = rgba(shape["ColorRange"])
    exposure = np.sqrt(max(shape["ColorRate"], shape["Intensity"]) / 16.)
    count = spawn["SpawnNum"][0]
    for cycle in range(spawn["LoopNum"][0]):
        birth = spawn["EmitterDelayFrame"][0] + cycle * spawn["IntervalFrame"][0]
        for _ in range(count):
            pos = 100 * np.array(fields["Transform3D"]["LocalPosition"])
            if emitter:
                # Center the source emitter volume on the weapon joint.
                ranges = np.array([emitter["Range" + axis] for axis in "XYZ"])
                extent = np.maximum(0., ranges[:, 0] + rng.uniform(-1., 1., 3) * ranges[:, 1])
                pos += 100 * rng.uniform(-1., 1., 3) * extent
            tint = color.copy() if entry == 1 else color + (other - color) * rng.random()
            tint[:3] *= exposure
            scalar = max(0., shape["SizeScalar"][1] + rng.uniform(-1., 1.) * shape["SizeScalar"][0])
            keys = []
            for age in range(duration):
                scale = scalar + series(anim.get("SizeScalarAdd", (0.,))[0],
                                        anim.get("SizeScalarCoef", (1.,))[0], age)
                length = shape["Length"][0] + series(anim.get("SizeYAdd", (0.,))[0],
                                                       anim.get("SizeYAddCoef", (1.,))[0], age)
                intensity = min(1., (age + 1) / max(1, appear), (duration - age) / max(1, fade))
                if blink:
                    phase = (age * blink["HighFrequency"][0] / 60.) % 1.
                    intensity *= blink["MaxRate"] if phase < blink["HighFrequencyWidth"][0] else blink["MinRate"]
                key = np.zeros(24, dtype="<f4")
                key[0] = 100 * scale * length
                key[5] = 100 * scale * shape["Width"][1]
                key[8] = shape["TextureRepeatNum"]
                key[9] = 0. if cone is None else cone["Spread"]
                key[12:15] = pos
                key[14] += series(speed, damping, age)
                key[16:20] = rect
                key[20:24] = tint
                key[23] *= intensity * shape["AlphaRate"]
                keys.append(key.tobytes())
            yield struct.pack("<4I4f", 9000, birth, duration, 1 | entry << 8, *distances) + b"".join(keys)


def build_weapon_ribbons(dump, output, descriptors, bindings, decode):
    groups = {}
    for provider, key in bindings:
        epv = provider["ID"]
        if epv in (9000, 9001) and "TypeRibbonLength" in descriptors[key]:
            if provider["RelationChildId"] != 30 or provider["RelationType"] != 0:
                raise ValueError("Expected weapon child 30 to own the ribbons")
            groups.setdefault(epv, []).append(key)
    if groups[9000] != groups[9001] or tuple(k[1] for k in groups[9000]) != RIBBON_ENTRIES:
        raise ValueError("Draw and sheath must share all five blade ribbons")
    emitters = [(index, descriptors[path, index]) for path, index in groups[9000]]
    uv_paths = {f["UVSequence"]["UVSPath"].lower() + ".7" for _, f in emitters}
    images = {}
    for path, raw in read_dump(dump, sorted(uv_paths)).items():
        uvs = UvsFile()
        uvs.read(raw, 7)
        pattern, = uvs.sequences[0].patterns
        if (pattern.left, pattern.top, pattern.right, pattern.bottom) != (0., 0., 1., 1.):
            raise ValueError("Expected a single full-frame ribbon texture")
        tex = uvs.textures[0].path.lower() + ".28"
        images[path] = texture(read_dump(dump, [tex])[tex], decode)
    width = max(img.shape[1] for img in images.values())
    height = sum(img.shape[0] for img in images.values())
    atlas = np.zeros((height, width, 4), dtype=np.uint8)
    rects = {}
    top = 0
    for path, img in images.items():
        h, w = img.shape[:2]
        atlas[top:top + h, :w] = img
        rects[path] = (.5 / width, (top + .5) / height, (w - 1.) / width, (h - 1.) / height)
        top += h
    records = [r for entry, f in emitters
               for r in ribbon_particles(entry, f, rects[f["UVSequence"]["UVSPath"].lower() + ".7"])]
    if len(records) != 29:
        raise ValueError("Unexpected weapon ribbon spawn schedule")
    (output / "weapon_ribbon.rgba").write_bytes(struct.pack("<2I", width, height) + atlas.tobytes())
    (output / "weapon_ribbon.timeline").write_bytes(struct.pack("<4sI", b"WRT1", len(records)) + b"".join(records))
    print("Weapon transitions: five source blade ribbons, 29 scheduled spawns")

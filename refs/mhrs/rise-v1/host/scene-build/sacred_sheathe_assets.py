"""Bake the visible specular term of Sacred Sheathe 50/6000."""
import struct

import numpy as np
from PIL import Image, ImageDraw

from import_rise_iai_fx import UvsFile
from import_rise_longsword_fx import read_dump, texture
from sacred_charge_assets import BODY_QUAD, SACRED_REFRACTION_UVS, particle_keys, rgba


def build_sacred_sheathe(dump, output, descriptors, bindings, decode):
    (provider, entry), = [(p, descriptors[k]) for p, k in bindings if p["ID"]==16000]
    spawn, material = entry["Spawn"], entry["Distortion"]
    if (provider["JointName"]!="Cog" or provider["UnparentFrame"]!=-1 or provider["RelationMotionSpeed"] or
        provider["PlaySpeed"]!=1. or provider["ActionOnProviderDestroy"]!=1 or not entry["ParentOptions"]["ParticleUseLocal"] or
        spawn["LoopNum"]!=[0,0] or spawn["MaxParticles"]!=2 or spawn["SpawnNum"]!=[1,1] or
        spawn["EmitterDelayFrame"]!=[8,8] or spawn["IntervalFrame"]!=[30,30] or material["DistortionType"]!=1):
        raise ValueError("Unexpected 0060 Sacred Sheathe emitter")

    uv_path = entry["UVSequence"]["UVSPath"].lower()+".7"
    if uv_path!=SACRED_REFRACTION_UVS:
        raise ValueError("Expected the shared Sacred Sheathe MSK4 atlas")
    uv = UvsFile()
    uv.read(read_dump(dump,[uv_path])[uv_path],7)
    if len(uv.textures)!=1 or len(uv.sequences)!=1 or len(uv.sequences[0].patterns)!=32:
        raise ValueError("Expected the 32-pattern Sacred Sheathe MSK4 atlas")
    path = uv.textures[0].path.lower()+".28"
    pixels = texture(read_dump(dump,[path])[path],decode).copy()
    height,width = pixels.shape[:2]
    patterns = uv.sequences[0].patterns
    coverage = Image.new("1",(width,height))
    draw = ImageDraw.Draw(coverage)
    for p in patterns:
        draw.polygon([(round(u*width),round(v*height)) for u,v in p.cutout_uvs],fill=1)
    pixels[~np.asarray(coverage,dtype=bool)] = 0

    def rect(i):
        p = patterns[i%len(patterns)]
        return p.left,p.top,p.right-p.left,p.bottom-p.top

    depth = [100*entry["FadeByDepth"][k] for k in ("NearStart","NearEnd","FarStart","FarEnd")]
    color = rgba(material["SpecularColor"])
    # The host uses R/G for the view-space offset and B/A for the specular term.
    rgb = color[:3]*2.**material["SpecularIntensity"]
    records = []
    for variant in range(4):
        life, keys = particle_keys(entry,BODY_QUAD,np.random.default_rng(16000+variant),color,rect)
        if life != 52:
            raise ValueError("Expected 52-frame Sacred Sheathe particles")
        keys = np.frombuffer(keys,"<f4").reshape(life,24).copy()
        keys[:,3] = material["Influence"]
        keys[:,20:23] = rgb
        birth = spawn["EmitterDelayFrame"][0]+spawn["IntervalFrame"][0]*variant
        records.append(struct.pack("<4I4f",16000,birth,life,2,*depth)+keys.tobytes())
    (output/"sacred_sheathe.rgba").write_bytes(struct.pack("<2I",width,height)+pixels.tobytes())
    (output/"sacred_sheathe.timeline").write_bytes(
        struct.pack("<4sIf",b"SSP1",len(records),material["SpecularPower"])+b"".join(records))
    print("Sacred Sheathe 50/6000: 32 cutout tiles, 8-frame delay, 30-frame interval")

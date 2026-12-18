"""Bake Sunbreak Sacred Sheathe charge particles for the Recomp scene pass."""
import struct

import numpy as np

from import_rise_iai_fx import UvsFile
from import_rise_longsword_fx import read_dump, texture
from iai_timeline_v2 import rotation, series


PERIOD = 360
BLADE_QUAD, BLADE_RIBBON, WORLD_QUAD, WORLD_RIBBON, BODY_QUAD, BLADE_REFRACTION = range(1, 7)
SACRED_REFRACTION_UVS = "vfx/mtu/tex_0004_cm_02_1100.uvs.7"


def rgba(packed):
    return np.array(struct.unpack("<4B", struct.pack("<I", packed)), float) / 255.


def particle_keys(fields, kind, rng, color, uv, *, vary_uv_rate=False):
    ribbon = kind in (BLADE_RIBBON, WORLD_RIBBON)
    shape = fields["TypeRibbonFollow" if ribbon else "TypeBillboard3D"]
    appear, hold, fade = (int(rng.integers(low, high + 1)) for low, high in
                          (fields["Life"][name] for name in ("AppearFrame", "KeepFrame", "VanishFrame")))
    life = appear + hold + fade
    spawn = np.array(fields["Transform3D"]["LocalPosition"]) * 100
    def scatter(pair):
        return pair[0] + rng.uniform(-pair[1], pair[1])
    if "EmitterShape3D" in fields:
        ranges = fields["EmitterShape3D"]
        spawn += 100*np.array([scatter(ranges["Range"+axis]) for axis in "XYZ"])
    velocity = fields.get("Velocity3D")
    speed = np.zeros(3)
    damping, gravity = 1., 0.
    if velocity:
        direction = np.array([scatter(velocity["DirectionVector"+axis]) for axis in "XYZ"])
        speed = direction * scatter(velocity["Speed"])
        damping, gravity = velocity["SpeedCoef"][0], scatter(velocity["GravityRate"])
    twist = fields.get("AngularVelocity3D")
    if twist:
        radius, spread = 100*scatter(twist["Radius"]), scatter(twist["AddRadius"])
        angles = np.array([scatter(twist["RotationAxis"+axis]) for axis in "XYZ"])
        spin = np.array([scatter(twist["AddRotationAxis"+axis]) for axis in "XYZ"])

    tint = rgba(shape["Color"])
    if color is None:
        tint += (rgba(shape["ColorRange"])-tint) * rng.random()
    else:
        tint = color.copy()
    # Use the scene's common linear-light exposure conversion for the source gain.
    gain = np.sqrt(shape["ColorRate"]/16.)
    tint[:3] *= gain
    base = np.zeros(16)
    if ribbon:
        base[0],base[15] = shape["HeadScale"], shape["ScalePlace1"]
        # The same Rise RibbonFollow fields drive the existing 150/300 and
        # 100/4600 tracks. The declared range pairs are offset in this version.
        base[5] = 100*shape["SizeScalar"][1]*shape["Width"][1]
        base[8],base[9] = 100*scatter(shape["StretchDistance"]), shape["ColorPlace1Ratio"]
        base[1:5],base[[6,7,10,11]] = rgba(shape["HeadColor"]), rgba(shape["ColorPlace1"])
        if color is None:
            base[1:4] *= tint[:3]
            base[[6,7,10]] *= tint[:3]
        else:
            # The Color expression supplies the rank color. Preserve the
            # stops' alpha and relative intensity without multiplying hues.
            base[1:4] = max(base[1:4])*tint[:3]
            base[[6,7,10]] = max(base[[6,7,10]])*tint[:3]
    else:
        base[8] = scatter((shape["EdgeBlendRange"],shape["Rotation"][0]))
        scalar = scatter((shape["Rotation"][1],shape["SizeScalar"][0]))
        width = scatter((shape["SizeScalar"][1],shape["SizeX"][0]))
        height = scatter((shape["SizeX"][1],shape["SizeY"][0]))
    anim = fields.get("ScaleAnim", {})
    def scale_delta(axis, age):
        prefix = "Size"+axis
        damping_field = "SizeScalarCoef" if axis=="Scalar" else prefix+"AddCoef"
        return series(anim.get(prefix+"Add",(0.,))[0],anim.get(damping_field,(1.,))[0],age)
    result = []
    first_pattern = fields["UVSequence"]["PatternNo"][0]
    if fields["UVSequence"]["Flags"] & 16:
        first_pattern = int(rng.integers(first_pattern, fields["UVSequence"]["PatternNo"][1]))
    play_speed = fields["UVSequence"]["PlaySpeed"]
    uv_rate = rng.uniform(*play_speed) if vary_uv_rate else play_speed[0]
    for age in range(life):
        key = base.copy()
        pos = spawn + series(speed,damping,age)
        pos[1] += .5*gravity*age*(age-1)
        if twist:
            theta = angles+series(spin,twist["AddRotationCoef"],age)
            distance = radius+series(spread,twist["AddRadiusCoef"],age)
            pos += np.array([distance,0,0]) @ rotation(theta,twist["RotationOrder"])
        key[12:15] = pos
        alpha = min(1., (age+1)/max(1,appear), (life-age)/max(1,fade))
        if ribbon:
            color_key = (1.,1.,1.,alpha*shape["AlphaRate"])
        else:
            # In this EFX version the scalar and X/Y bases occupy the second
            # float of Rotation, SizeScalar and SizeX respectively.
            size = 100*max(0.,scalar+scale_delta("Scalar",age))
            key[0] = size*max(0.,width+scale_delta("X",age))
            key[5] = size*max(0.,height+scale_delta("Y",age))
            color_key = (*tint[:3],alpha*tint[3])
        pattern = first_pattern+int(age*uv_rate)
        result.append(np.concatenate((key,uv(pattern),color_key)).astype("<f4").tobytes())
    return life,b"".join(result)


def build_sacred_charge(dump, output, descriptors, bindings, decode):
    emitters = []
    for provider,key in bindings:
        group = provider["ID"]
        if not 2000 <= group <= 2002:
            continue
        fields = descriptors[key]
        ribbon = "TypeRibbonFollow" in fields
        if "Distortion" in fields:
            if (key[1]!=3 or provider["JointName"]!="_j001" or
                    fields["Distortion"]["DistortionType"]!=1 or not fields["ParentOptions"]["ParticleUseLocal"]):
                raise ValueError("Unexpected Sacred Sheathe blade distortion")
            kind = BLADE_REFRACTION
        elif provider["JointName"]=="_j001":
            kind = BLADE_RIBBON if ribbon else BLADE_QUAD
        elif provider["JointName"]=="Cog":
            kind = WORLD_RIBBON if ribbon else BODY_QUAD if fields["ParentOptions"]["ParticleUseLocal"] else WORLD_QUAD
        else:
            raise ValueError("Unexpected Sacred Sheathe provider attachment")
        uv_path = fields["UVSequence"]["UVSPath"].lower()+".7"
        if kind==BLADE_REFRACTION and uv_path!=SACRED_REFRACTION_UVS:
            raise ValueError("Expected the shared Sacred Sheathe MSK4 atlas")
        emitters.append((group,key[1],kind,fields,provider,uv_path))
    if [sum(r[0]==tier for r in emitters) for tier in (2000,2001,2002)] != [3,7,7]:
        raise ValueError("Unexpected Sacred Sheathe charge emitters")

    uv_files = {}
    for path, data in read_dump(dump,{r[5] for r in emitters}).items():
        uv = UvsFile()
        uv.read(data,7)
        if len(uv.textures)!=1 or len(uv.sequences)!=1:
            raise ValueError("Unexpected Sacred Sheathe animation atlas")
        uv_files[path] = uv
    color_maps = {uv_files[e[5]].textures[0].path.lower()+".28" for e in emitters if e[2]!=BLADE_REFRACTION}
    images = {path:texture(data,decode) for path,data in read_dump(dump,color_maps).items()}
    width, height = max(a.shape[1] for a in images.values()), sum(a.shape[0] for a in images.values())
    atlas = np.zeros((height,width,4),np.uint8)
    bounds = {}
    top = 0
    for path,img in images.items():
        h,w = img.shape[:2]
        atlas[top:top+h,:w] = img
        bounds[path] = (top,w,h)
        top += h

    records = []
    tail, burst_length = 0, 0
    for group,entry,kind,fields,provider,uv_path in sorted(emitters,key=lambda e:e[:2]):
        u = uv_files[uv_path]
        refraction = kind==BLADE_REFRACTION
        top,w,h = (0,width,height) if refraction else bounds[u.textures[0].path.lower()+".28"]
        patterns = u.sequences[0].patterns
        def rect(index):
            p = patterns[index%len(patterns)]
            return (p.left*w/width,(top+p.top*h)/height,(p.right-p.left)*w/width,(p.bottom-p.top)*h/height)
        spawn = fields["Spawn"]
        local = kind <= BLADE_RIBBON or refraction
        rgb = provider.get("ExternColor")
        if local and (not rgb or spawn["LoopNum"]!=[0,0]):
            raise ValueError("Unexpected Sacred Sheathe weapon aura parameters")
        tint = None if rgb is None else np.array([rgb[c] for c in "rgba"],float)/255.
        # Identical blade timing across tiers comes from the shared EFX groups.
        rng = np.random.default_rng(entry if local else (group*64+entry))
        delay = spawn["EmitterDelayFrame"][0]+int(provider["DelayFrame"])
        alive = []
        limit = PERIOD if local else spawn["LoopNum"][0]
        cycle = 0
        distance = spawn["IntervalFrame"]
        while (delay < limit if local else cycle < limit):
            alive = [end for end in alive if end>delay]
            for _ in range(min(spawn["SpawnNum"][0],spawn["MaxParticles"]-len(alive))):
                life,keys = particle_keys(fields,kind,rng,tint,rect,vary_uv_rate=refraction)
                if refraction:
                    material = fields["Distortion"]
                    expression = fields["DistortionExpression"]
                    (color_term,) = expression["expressions"]["expressions"]
                    if (expression["expressionBits"]!=[8] or color_term["components"]!=[
                            {"type":4, "data":{"parameterHash":1124845316}}]):
                        raise ValueError("Expected the Extern Color expression on blade specular")
                    values = np.frombuffer(keys,"<f4").reshape(life,24).copy()
                    values[:,2] = material["SpecularPower"]
                    values[:,3] = material["Influence"]
                    values[:,20:23] = tint[:3]*2.**material["SpecularIntensity"]
                    keys = values.tobytes()
                depth = [100*fields["FadeByDepth"][k] for k in ("NearStart","NearEnd","FarStart","FarEnd")]
                records.append(struct.pack("<4I4f",group,delay,life,kind|(entry<<8),*depth)+keys)
                alive.append(delay+life)
                if local:
                    tail=max(tail,life)
                else:
                    burst_length=max(burst_length,delay+life)
            delay += int(rng.integers(distance[0],distance[1]+1))
            cycle += 1
    (output/"sacred_charge.rgba").write_bytes(struct.pack("<2I",width,height)+atlas.tobytes())
    (output/"sacred_charge.timeline").write_bytes(struct.pack("<4sI",b"SCR1",len(records))+b"".join(records))
    with (output/"spirit_frames.h").open("a",encoding="ascii") as out:
        out.write(f"enum {{ sacred_charge_tail={tail}, sacred_charge_burst={burst_length} }};\n")
    print(f"Sacred Sheathe charge: {len(emitters)} emitters, {len(records)} particles, {width}x{height} RGBA")

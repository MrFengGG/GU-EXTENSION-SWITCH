"""Bake the visible 0071 EFX strands, flashes and expanding field meshes."""
import struct

import numpy as np
from PIL import Image, ImageDraw

from import_rise_iai_fx import UvsFile
from import_rise_longsword_fx import read_dump, texture
from iai_timeline_v2 import rotation, series
from sacred_charge_assets import BODY_QUAD, SACRED_REFRACTION_UVS, particle_keys, rgba


ROOT_QUAD, WRIST_QUAD, PRECAST_MESH, WRIST_MESH, FIELD_WAVE, FIELD_SWIRL = range(1, 7)
# The MOT160 action writes CurrentScale / BaseScale to the EFX parameter Scale.
FIELD_BASE_METRES, FIELD_CURRENT_METRES = 15., 20.
FIELD_SCALE_PARAMETER_HASH = 824050869


def build_harvest_wrist_optics(dump, output, charging, release, wrist_rect):
    provider, fields = charging
    wrist_provider, wrist_fields = release
    spawn, parent, material = (fields[name] for name in ("Spawn", "ParentOptions", "Distortion"))
    uv_path = fields["UVSequence"]["UVSPath"].lower()+".7"
    if (provider["DelayFrame"] or provider["RelationMotionSpeed"] or
        parent["BoneName"]!="L_Finger_06" or not parent["ParticleUseLocal"] or
        parent["ConstInheritRate"]!=[1.,0.] or parent["ConstReleaseFrame"]!=[6,0] or
        fields["Transform3D"]["LocalPosition"]!=[0.,0.,0.] or
        spawn["LoopNum"]!=[10,0] or spawn["SpawnNum"]!=[1,1] or
        spawn["EmitterDelayFrame"]!=[8,8] or spawn["IntervalFrame"]!=[8,8] or
        material["DistortionType"]!=1 or uv_path!=SACRED_REFRACTION_UVS):
        raise ValueError("Unexpected 0071 left-finger refraction emitter")
    uv = UvsFile()
    uv.read(read_dump(dump,[uv_path])[uv_path],7)
    sequence, = uv.sequences

    def rect(index):
        p = sequence.patterns[index % len(sequence.patterns)]
        return p.left,p.top,p.right-p.left,p.bottom-p.top

    color = rgba(material["SpecularColor"])
    depth = [100*fields["FadeByDepth"][axis] for axis in ("NearStart","NearEnd","FarStart","FarEnd")]
    rng = np.random.default_rng(3010*64+5)
    packets = []
    for slot in range(spawn["LoopNum"][0]):
        born = spawn["EmitterDelayFrame"][0]+slot*spawn["IntervalFrame"][0]
        life, keys = particle_keys(fields,BODY_QUAD,rng,color,rect,vary_uv_rate=True)
        frames = np.frombuffer(keys,"<f4").reshape(life,24).copy()
        frames[:,2] = material["SpecularPower"]
        frames[:,3] = material["Influence"]
        frames[:,20:23] = color[:3]*2.**material["SpecularIntensity"]
        packets.append(struct.pack("<4I4f",3010,born,life,2,*depth)+frames.tobytes())

    material = wrist_fields["Distortion"]
    if (wrist_provider["JointName"]!="L_Finger_06" or wrist_provider["DelayFrame"]!=86 or
        wrist_provider["RelationMotionSpeed"] or wrist_fields["ParentOptions"]["ParticleUseLocal"] or
        wrist_fields["Spawn"]["EmitterDelayFrame"]!=[0,0] or
        material["DistortionType"]!=2 or material["SpecularPower"]!=0.):
        raise ValueError("Unexpected 0071 release refraction emitter")
    color = rgba(material["SpecularColor"])
    depth = [100*wrist_fields["FadeByDepth"][axis] for axis in ("NearStart","NearEnd","FarStart","FarEnd")]
    life, keys = particle_keys(wrist_fields,BODY_QUAD,rng,color,wrist_rect)
    frames = np.frombuffer(keys,"<f4").reshape(life,24).copy()
    frames[:,2] = material["SpecularPower"]
    frames[:,3] = material["Influence"]
    packets.append(struct.pack("<4I4f",3010,int(wrist_provider["DelayFrame"]),life,4,*depth)+frames.tobytes())
    (output/"harvest_wrist_optics.timeline").write_bytes(struct.pack("<4sI",b"HMO1",len(packets))+b"".join(packets))


def mesh_keys(entry, rng, field):
    shape, life = entry["TypeMesh"], entry["Life"]
    appear, hold, fade = (int(rng.integers(low, high+1)) for low,high in
                          (life[key] for key in ("AppearFrame","KeepFrame","VanishFrame")))
    duration = appear+hold+fade
    transform = entry["Transform3D"]
    origin = 100*np.array(transform["LocalPosition"])
    scale, turn = entry["ScaleAnim"], entry["RotateAnim"]
    velocity = entry.get("Velocity3D",{})
    direction = np.array([velocity.get("DirectionVector"+axis,[0.])[0] for axis in "XYZ"])
    travel = velocity.get("Speed",[0.])[0]

    def sample(pair):
        return pair[0]+rng.uniform(-pair[1],pair[1])

    axes = np.array([sample(shape["Scale"+axis]) for axis in "XYZ"])
    start_angles = np.array([sample(shape["Rotation"+axis]) for axis in "XYZ"])
    spin = np.array([sample(turn["RotationAdd"+axis]) for axis in "XYZ"])
    scale_mul = sample(shape["ScaleMultiplier"])
    material = {v["PropertyNameUTF8Hash"]:struct.unpack("<4f",bytes(v["rawValue"]))
                for v in shape["properties"] if len(bytes(v["rawValue"]))==16}
    clip = entry["TypeMeshClip"]["clipData"]
    if [v["mdfPropertyHash"] for v in clip["mdfProperties"]]!=[3869964522]:
        raise ValueError("Expected the 0071 material AlphaPow animation")
    frames = clip["frames"]
    u_speed,v_speed,u_scale,v_scale = material[683451600]
    tint = rgba(shape["Color"])
    tint[:3] *= np.sqrt(material[3856540929][2]/16.)
    horizontal_scale = 1.
    if field:
        expression = entry["Transform3DExpression"]
        terms = expression["expressions"]["expressions"]
        if (expression["expressionBits"]!=[320] or
                (expression["scaleX"],expression["scaleZ"])!=(2,2) or len(terms)!=2):
            raise ValueError("Expected the field expression to multiply X and Z")
        for term in terms:
            if term["components"]!=[
                {"type":4,"data":{"parameterHash":FIELD_SCALE_PARAMETER_HASH}},
                {"type":0,"data":{"value":1.}},
                {"type":1,"data":{"value":1}},
            ]:
                raise ValueError("Expected the Scale + 1 axis expression")
        horizontal_scale = FIELD_CURRENT_METRES/FIELD_BASE_METRES+1.
        tint[3] *= material[955687951][2]
    keys = []
    for age in range(duration):
        local = np.eye(4)
        size = scale_mul+series(scale["SizeScalarAdd"][0],scale["SizeScalarCoef"][0],age)
        extent = axes+[series(scale["Size"+axis+"Add"][0],scale["Size"+axis+"AddCoef"][0],age) for axis in "XYZ"]
        angles = start_angles+[series(v,turn["RotationCoef"+axis][0],age) for v,axis in zip(spin,"XYZ")]
        local[:3,:3] = np.diag(100*size*extent) @ rotation(angles,shape["RotationOrder"])
        local[:3,[0,2]] *= horizontal_scale
        local[3,:3] = origin+direction*series(travel,velocity.get("SpeedCoef",[1.])[0],age)
        alpha_power = np.interp(age,[k["frameTime"] for k in frames],[k["value"] for k in frames])
        rect = (age*u_speed/60,age*v_speed/60,u_scale,v_scale)
        color = tint.copy()
        color[3] *= min(1.,(age+1)/max(1,appear),(duration-age)/max(1,fade))
        keys.append(np.concatenate((local.ravel(),rect,color,[alpha_power])).astype("<f4").tobytes())
    return duration,b"".join(keys)


def build_harvest_cast(dump, output, descriptors, bindings, decode, geometry, write_mesh):
    optics = {k[1]:(p,descriptors[k]) for p,k in bindings if p["ID"]==3010 and k[1] in (5,17)}
    release_fields = optics[17][1]
    eyes = {1,2,3,4,6,7,8,9,11,12,16}
    strands = {18,19,20,21,22,23}
    waves = {14:FIELD_WAVE,15:FIELD_SWIRL}
    emitters = {key[1]:(provider,descriptors[key]) for provider,key in bindings
                if provider["ID"]==3010 and key[1] in eyes|strands|waves.keys()}
    if set(emitters)!=eyes|strands|waves.keys():
        raise ValueError("Expected the 0071 visible core emitters")
    meshes = {18:"harvest_precast.meshbin",21:"harvest_wrist.meshbin",
              14:"harvest_field_wave.meshbin",15:"harvest_field_swirl.meshbin"}
    path = emitters[18][1]["TypeMesh"]["MeshPath"]
    if any(emitters[i][1]["TypeMesh"]["MeshPath"]!=path for i in strands):
        raise ValueError("Expected one 1103 mesh shared across the cast")
    resources = {}
    for i,name in meshes.items():
        shape = emitters[i][1]["TypeMesh"]
        resources[name] = (shape["MeshPath"].lower()+".2008058288",shape["texPaths"][0].lower()+".28")
    raw = read_dump(dump,{p for pair in resources.values() for p in pair})
    for name,(mesh,tex) in resources.items():
        vertices,indices = geometry(raw[mesh])
        write_mesh(output/name,vertices,indices,texture(raw[tex],decode))

    uv_files = {}
    release_uv_path = release_fields["UVSequence"]["UVSPath"].lower()+".7"
    paths = {emitters[i][1]["UVSequence"]["UVSPath"].lower()+".7" for i in eyes}
    for path,data in read_dump(dump,paths|{release_uv_path}).items():
        uv = UvsFile()
        uv.read(data,7)
        if len(uv.textures)!=1 or len(uv.sequences)!=1:
            raise ValueError("Unexpected Harvest Moon sprite atlas")
        uv_files[path] = uv
    images = {path:texture(data,decode) for path,data in
              read_dump(dump,{u.textures[0].path.lower()+".28" for u in uv_files.values()}).items()}
    release_uv = uv_files[release_uv_path]
    release_tex = release_uv.textures[0].path.lower()+".28"
    release_pixels = images[release_tex].copy()
    h,w = release_pixels.shape[:2]
    coverage = Image.new("1",(w,h))
    draw = ImageDraw.Draw(coverage)
    for pattern in release_uv.sequences[0].patterns:
        draw.polygon([(round(u*w),round(v*h)) for u,v in pattern.cutout_uvs],fill=1)
    release_pixels[~np.asarray(coverage,dtype=bool)] = 0
    images[release_tex] = release_pixels
    width,height = max(v.shape[1] for v in images.values()),sum(v.shape[0] for v in images.values())
    atlas = np.zeros((height,width,4),np.uint8)
    bounds = {}
    top = 0
    for path,img in images.items():
        h,w = img.shape[:2]
        atlas[top:top+h,:w] = img
        bounds[path] = (top,w,h)
        top += h

    def atlas_rect(uv,index):
        top,w,h = bounds[uv.textures[0].path.lower()+".28"]
        patterns = uv.sequences[0].patterns
        q = patterns[index%len(patterns)]
        return (q.left*w/width,(top+q.top*h)/height,(q.right-q.left)*w/width,(q.bottom-q.top)*h/height)

    build_harvest_wrist_optics(dump,output,optics[5],optics[17],
                              lambda index: atlas_rect(release_uv,index))
    packets = []
    for i,(provider,fields) in sorted(emitters.items()):
        spawn,parent = fields["Spawn"],fields["ParentOptions"]
        hand = provider["JointName"]=="L_Finger_06"
        mesh = i in strands or i in waves
        kind = (WRIST_MESH if hand else PRECAST_MESH) if mesh else (WRIST_QUAD if hand else ROOT_QUAD)
        if i in waves:
            kind = waves[i]
            if provider["DelayFrame"]!=84 or parent["BoneName"]!="Cog":
                raise ValueError("Unexpected 0071 field provider")
        if (hand and provider["DelayFrame"]!=86) or provider["RelationMotionSpeed"]:
            raise ValueError("Unexpected 0071 attachment or clock")
        fade = fields["FadeByDepth"]
        depth = [100*fade[key] for key in ("NearStart","NearEnd","FarStart","FarEnd")]
        weight,release = (parent["ConstInheritRate"][0],parent["ConstReleaseFrame"][0]) if mesh else (0.,0)
        delay = int(provider["DelayFrame"])+spawn["EmitterDelayFrame"][0]
        rng = np.random.default_rng(3010*64+i)
        if not mesh:
            uv = uv_files[fields["UVSequence"]["UVSPath"].lower()+".7"]

        for batch in range(spawn["LoopNum"][0]):
            born = delay+batch*spawn["IntervalFrame"][0]
            for _ in range(spawn["SpawnNum"][0]):
                if mesh:
                    life,keys = mesh_keys(fields,rng,i in waves)
                else:
                    # The white Range value is not a white endpoint for the
                    # cyan cast flash. Keep the authored Color and its alpha.
                    color = rgba(fields["TypeBillboard3D"]["Color"])
                    life,keys = particle_keys(fields,BODY_QUAD,rng,color,lambda index: atlas_rect(uv,index))
                    frames = np.ones((life,25),dtype="<f4")
                    frames[:,:24] = np.frombuffer(keys,dtype="<f4").reshape(life,24)
                    if blink:=fields.get("Blink"):
                        nominal = np.arange(life)*blink["HighFrequency"][0]/60 % 1
                        frames[:,23] *= np.where(nominal<blink["HighFrequencyWidth"][0],blink["MaxRate"],blink["MinRate"])
                    keys = frames.tobytes()
                packets.append(struct.pack("<4I6f",3010,born,life,kind|(i<<8),*depth,weight,release)+keys)
    (output/"harvest_cast.rgba").write_bytes(struct.pack("<2I",width,height)+atlas.tobytes())
    (output/"harvest_cast.timeline").write_bytes(struct.pack("<4sI",b"HMC1",len(packets))+b"".join(packets))
    print(f"Harvest Moon 0071: {len(emitters)} emitters, {len(packets)} spawns")


def build_harvest_touch(dump, output, descriptors, bindings, decode):
    emitters = {key[1]: (provider, descriptors[key]) for provider, key in bindings
                if provider["ID"] == 3005 and key[1] in (4, 6)}
    if set(emitters) != {4, 6}:
        raise ValueError("Expected two visible Touch_Impact emitters")
    uv_path, = {fields["UVSequence"]["UVSPath"].lower() + ".7" for _, fields in emitters.values()}
    uv = UvsFile()
    uv.read(read_dump(dump, [uv_path])[uv_path], 7)
    sequence, = uv.sequences
    tex_path = uv.textures[0].path.lower() + ".28"
    pixels = texture(read_dump(dump, [tex_path])[tex_path], decode).copy()
    height, width = pixels.shape[:2]
    if len(sequence.patterns) != 32 or not tex_path.endswith("_alpg.tex.28"):
        raise ValueError("Unexpected Touch_Impact atlas")
    mask = Image.new("1", (width, height))
    draw = ImageDraw.Draw(mask)
    for pattern in sequence.patterns:
        draw.polygon([(u * width - .5, v * height - .5) for u, v in pattern.cutout_uvs], fill=1)
    pixels[~np.asarray(mask), 3] = 0

    packets = []
    for entry, (provider, fields) in sorted(emitters.items()):
        short = entry == 4
        duration = 8 if short else 30
        uv_sequence = fields["UVSequence"]
        if (provider["DelayFrame"] or provider["RelationMotionSpeed"] or
                fields["Spawn"]["EmitterDelayFrame"] != [0, 0] or
                fields["ParentOptions"]["ParticleUseLocal"] or
                fields["Life"]["VanishFrame"] != [duration, duration] or
                uv_sequence["Flags"] != (2 if short else 32) or
                uv_sequence["PatternNo"] != ([0, 32] if short else [0, 5])):
            raise ValueError("Unexpected Touch_Impact timing or UV playback")

        def rect(index):
            # The outer AdAcPd layer pauses on its source start pattern.
            q = sequence.patterns[index % uv_sequence["PatternNo"][1] if short else uv_sequence["PatternNo"][0]]
            return q.left, q.top, q.right - q.left, q.bottom - q.top

        shape = fields["TypeBillboard3D"]
        rng = np.random.default_rng(3005 * 64 + entry)
        life, keys = particle_keys(fields, BODY_QUAD, rng, rgba(shape["Color"]), rect)
        if life != duration:
            raise ValueError("Unexpected Touch_Impact key count")
        if not short:
            correction, wave = fields["AlphaCorrection"], fields["ProceduralDistortion"]
            authored_wave = tuple(round(wave[k],2) for k in ("WaveFrequency","WaveAmplitude","WaveAmplitudeCoef",
                                                            "WaveOffset","WaveTimer","SpinInit"))
            if correction["Flags"]!=1 or correction["CurveConst"] or shape["AlphaRate"] or authored_wave!=(1.,.12,.5,1.,.3,.5):
                raise ValueError("Unexpected Touch_Impact outer dissolution material")
            frames = np.frombuffer(keys,"<f4").reshape(life,24).copy()
            frames[:,2:4] = correction["LowPass"],correction["HighPass"]
            frames[:,6] = wave["WaveOffset"]
            keys = frames.tobytes()
        depth = [100 * fields["FadeByDepth"][k] for k in ("NearStart", "NearEnd", "FarStart", "FarEnd")]
        packets.append(struct.pack("<4I4f", 3005, 0, life, entry << 8 | 2, *depth) + keys)
    (output / "harvest_touch.rgba").write_bytes(struct.pack("<2I", width, height) + pixels.tobytes())
    (output / "harvest_touch.timeline").write_bytes(struct.pack("<4sI", b"HTC1", len(packets)) + b"".join(packets))
    print("Harvest Moon 0070: two original Touch_Impact layers, 8 and 30 frames")

"""Export the original indexed geometry, vertex colour, texture and emitter records for the local Recomp sample."""
import argparse
import _ctypes
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

import numpy as np
from PIL import Image, ImageDraw
from import_rise_iai_fx import UvsFile, source
from import_rise_longsword_fx import DIVIDING, DIVIDING_MESH, FLASH, MTU, TRAIL, TRAIL_MESH, read_dump, texture
from import_rise_longsword_fx import astc_decoder
from iai_timeline_v2 import bake, pattern_phase, rotation, series
from sacred_charge_assets import BODY_QUAD, build_sacred_charge, particle_keys, rgba as effect_rgba
from sacred_sheathe_assets import build_sacred_sheathe
from harvest_cast_assets import build_harvest_cast, build_harvest_touch
from weapon_ribbon_assets import build_weapon_ribbons
from cut_flash_assets import build_cut_flashes
from scroll_light_assets import build_scroll_light
from sacred_release_assets import build_sacred_release
from sacred_close_assets import build_sacred_close
from aiki_success_assets import build_aiki_success
from harvest_ribbons import build as build_ribbons


def geometry(data):
    if data[:8] != b"MESH\x0d\xd0\xa2\x77":
        raise ValueError("Unsupported effect mesh revision")
    def pointer(offset):
        return struct.unpack_from("<Q", data, offset)[0]
    group = pointer(pointer(pointer(24) + 64) + 16)
    count = struct.unpack_from("<I", data, group + 8)[0]
    _, faces, first, base = struct.unpack_from("<4I", data, group + 16)
    if first or base or data[group + 1] != 1 or faces % 3:
        raise ValueError("Expected a single indexed triangle mesh")
    layout, verts, indices, _, _, n = struct.unpack_from("<QQQIIH", data, pointer(80))
    streams = dict((kind, (stride, offset)) for kind, stride, offset in
                   (struct.unpack_from("<HHI", data, layout + i*8) for i in range(n)))

    def read(kind, dtype, width):
        stride, offset = streams[kind]
        if stride != width*np.dtype(dtype).itemsize:
            raise ValueError(f"Unsupported stream stride {stride}")
        return np.frombuffer(data, dtype, count*width, verts+offset).reshape(count, width)

    xyz = read(0, "<f4", 3)
    uv = read(2, "<f2", 2)
    color = read(5, "u1", 4)
    vertices = np.concatenate((xyz, uv, color/255), axis=1).astype("<f4")
    triangles = np.frombuffer(data, "<u2", faces, indices)
    if not np.isfinite(vertices).all() or triangles.max() >= count:
        raise ValueError("Invalid vertex/index data")
    return vertices, triangles


def write_mesh(path, vertices, indices, pixels):
    h,w=pixels.shape[:2]
    path.write_bytes(struct.pack("<4s5I",b"IAI1",len(vertices),len(indices),w,h,36)
                     +vertices.tobytes()+indices.tobytes()+pixels.tobytes())


def build_spirit_halo(output, vertices):
    # The four sides of 1010 share the same UV centreline along the arc.
    centre = np.unique(vertices[vertices[:,3]==.5][:,[0,1,2,4]],axis=0)
    centre = centre[np.argsort(centre[:,3])]
    if len(centre)!=43 or np.any(np.diff(centre[:,3])<=0):
        raise ValueError("Unexpected Spirit 1010 centreline")
    position = centre[:,:3]
    tangent = np.gradient(position,axis=0)
    strip = np.ones((len(centre),2,9),dtype="<f4")
    strip[:,:,:3] = position[:,None,:]
    strip[:,:,3] = (0,1)
    strip[:,:,4] = centre[:,3,None]
    strip[:,:,5:8] = tangent[:,None,:]
    triangles = np.arange(0,2*(len(centre)-1),2)[:,None]+[0,1,3,0,3,2]
    # The strip samples the existing 1010 atlas in the scene pass.
    write_mesh(output/"spirit_halo.meshbin",strip.reshape(-1,9),triangles.astype("<u2").ravel(),
               np.zeros((1,1,4),dtype=np.uint8))


def build_water(dump, output, descriptors, bindings, decode):
    entries=[(e,k,descriptors[k]) for e,k in bindings if e["ID"]==34020 and "TypeMesh" in descriptors[k]]
    if len(entries)!=3:
        raise ValueError("Expected three authored Water Moon mesh emitters")
    shape=entries[0][2]["TypeMesh"]
    mesh=shape["MeshPath"].lower()+".2008058288"
    base=shape["texPaths"][0].lower()+".28"
    resources=read_dump(dump,[mesh,base])
    vertices,indices=geometry(resources[mesh])
    pixels=texture(resources[base],decode)
    write_mesh(output/"water.meshbin",vertices,indices,pixels)
    packets=[]
    for provider,key,entry in entries:
        spawn,life,shape=entry["Spawn"],entry["Life"],entry["TypeMesh"]
        # ASCII property IDs in the source MDF's parameter table.
        material={prop["PropertyNameUTF8Hash"]:struct.unpack("<4f",bytes(prop["rawValue"]))
                  for prop in shape["properties"]}
        u_offset,v_offset=(material[prop][2] for prop in (1800331099,4240880131))
        u_speed,v_speed,u_scale,v_scale=material[683451600]
        emissive=material[3856540929][2]
        origin=np.array([provider["Offset"][axis] for axis in "xyz"])+entry["Transform3D"]["LocalPosition"]
        count=spawn["SpawnNum"][0]
        loops=spawn["LoopNum"][0]
        for i in range(min(spawn["MaxParticles"],count*max(loops,1))):
            rng=np.random.default_rng(4020+100*key[1]+i)
            matrix=np.eye(4)
            angles=[rng.uniform(-pair[1],pair[1])+pair[0]
                    for pair in (shape["Rotation"+axis] for axis in "XYZ")]
            scale=np.array([shape["Scale"+axis][0] for axis in "XYZ"])*shape["ScaleMultiplier"][0]
            matrix[:3,:3]=np.diag(100*scale)@rotation(angles)
            offset=origin.copy()
            emitter=entry.get("EmitterShape3D")
            if emitter:
                phi=rng.uniform(0,2*np.pi)
                radius=np.sqrt(rng.uniform(0,1))
                offset[[0,2]]+=radius*np.array([np.cos(phi),np.sin(phi)])*[
                    emitter["RangeX"][0],emitter["RangeZ"][0]]
            matrix[3,:3]=offset*100
            appear,hold,fade=(int(rng.integers(pair[0],pair[1]+1)) for pair in
                              (life[name] for name in ("AppearFrame","KeepFrame","VanishFrame")))
            duration=appear+hold+fade
            delay=spawn["EmitterDelayFrame"][0]+i//count*spawn["IntervalFrame"][0]
            # The late web remains at full opacity through the original MOT126 stance.
            hold_age=appear+hold if key[1]==1 and life["Flags"] & 1 else 0
            color=np.array(struct.unpack("<4B",struct.pack("<I",shape["Color"])),dtype=float)/255
            frames=[]
            for age in range(duration):
                uv=(u_offset+age*u_speed/60,v_offset+age*v_speed/60,u_scale,v_scale)
                tint=color.copy()
                tint[3]*=min(1.,age/max(1,appear),(duration-age)/max(1,fade))
                frames.append(np.concatenate((matrix.flatten(),uv,tint)).astype("<f4").tobytes())
            packets.append(struct.pack("<4I",4020+key[1],delay,duration,hold_age)
                           +struct.pack("<f",emissive)+b"".join(frames))
    (output/"water.timeline").write_bytes(struct.pack("<4sI",b"WAT1",len(packets))+b"".join(packets))
    print(f"Water Moon: {len(vertices)} vertices, {len(indices)//3} triangles, {len(packets)} spawns")


def build_tempered(dump, output, descriptors, bindings, decode):
    sprites = [(key[1], descriptors[key]) for provider, key in bindings
               if provider["ID"] == 34030 and key[1] in (1, 2, 7)]
    if {n for n, _ in sprites} != {1, 2, 7}:
        raise ValueError("Expected the three visible Cutout emitters of 100/4030")
    uv_paths = [entry["UVSequence"]["UVSPath"].lower() + ".7" for _, entry in sprites]
    image_paths = []
    uv_data = read_dump(dump, uv_paths)
    for path in uv_paths:
        uv = UvsFile()
        uv.read(uv_data[path], 7)
        pattern, = uv.sequences[0].patterns
        if (pattern.left, pattern.top, pattern.right, pattern.bottom) != (0, 0, 1, 1):
            raise ValueError("Unexpected Tempered Spirit Blade sprite bounds")
        image_paths.append(uv.textures[0].path.lower() + ".28")
    textures = read_dump(dump, image_paths)
    images = [texture(textures[path], decode) for path in image_paths]
    width = max(image.shape[1] for image in images)
    height = sum(image.shape[0] for image in images)
    atlas = np.zeros((height, width, 4), np.uint8)
    packets = []
    top = 0
    for (index, entry), image in zip(sprites, images):
        h, w = image.shape[:2]
        atlas[top:top+h, :w] = image
        rect = (0, top/height, w/width, h/height)
        top += h
        shape, life = entry["TypeBillboard3D"], entry["Life"]
        ramp, hold, fade = (life[k][0] for k in ("AppearFrame", "KeepFrame", "VanishFrame"))
        duration = ramp + hold + fade
        rgba = np.array(struct.unpack("<4B", struct.pack("<I", shape["Color"])), dtype=float)/255
        # Convert the HDR gain once in linear space. The shader squares the
        # stored tint when it converts it for the additive scene pass.
        rgba[:3] *= np.sqrt(max(1., shape["ColorRate"]/36.))
        scale = entry.get("ScaleAnim", {})
        frames = []
        for age in range(duration):
            size = shape["Rotation"][1] + series(scale.get("SizeScalarAdd", [0.])[0],
                                                 scale.get("SizeScalarCoef", [1.])[0], age)
            key = np.eye(4)
            key[0, 0] = 100*size*shape["SizeScalar"][1]
            key[1, 1] = 100*size*shape["SizeX"][1]
            tint = rgba.copy()
            tint[3] *= min(1., (age+1)/max(1, ramp), (duration-age)/max(1, fade))
            frames.append(np.concatenate((key.flatten(), rect, tint)).astype("<f4").tobytes())
        depth=entry["FadeByDepth"]
        distance=[100*depth[k] for k in ("NearStart","NearEnd","FarStart","FarEnd")]
        packets.append(struct.pack("<4I4f", index, entry["Spawn"]["EmitterDelayFrame"][0], duration, 1,*distance)
                       + b"".join(frames))
    (output/"tempered.rgba").write_bytes(struct.pack("<2I", width, height) + atlas.tobytes())
    (output/"tempered.timeline").write_bytes(struct.pack("<4sI", b"SAC1", len(packets)) + b"".join(packets))


def build_tempered_silk(dump, output, descriptors, bindings, decode):
    (provider,entry),=[(p,descriptors[k]) for p,k in bindings if p["ID"]==34600]
    shape=entry["TypeRibbonFollow"]
    parent=entry["ParentOptions"]
    if (parent["BoneName"]!="Cog" or not parent["ParticleUseLocal"] or
        provider["RelationMotionSpeed"] or provider["PlaySpeed"]!=1 or
        entry["Spawn"]["MaxParticles"]!=1 or shape["TextureRepeatNum"]!=0):
        raise ValueError("Unexpected Tempered Spirit Blade ribbon attachment")
    path=entry["UVSequence"]["UVSPath"].lower()+".7"
    uv=UvsFile()
    uv.read(read_dump(dump,[path])[path],7)
    pattern,=uv.sequences[0].patterns
    image=uv.textures[0].path.lower()+".28"
    pixels=texture(read_dump(dump,[image])[image],decode)
    # RibbonTf runs from the bright head at source V=0 toward the tail.
    # The host strip runs along U from the oldest point to the newest.
    pixels=np.ascontiguousarray(pixels[::-1].transpose(1,0,2))
    height,width=pixels.shape[:2]
    appear,hold,fade=(entry["Life"][k][0] for k in ("AppearFrame","KeepFrame","VanishFrame"))
    delay=int(provider["DelayFrame"]+entry["Spawn"]["EmitterDelayFrame"][0])
    if (shape["ColorPlace1"]!=shape["ColorPlace2"] or shape["ScalePlace1"]!=shape["ScalePlace2"] or
        shape["ColorPlace1Ratio"]!=shape["ScalePlace1Ratio"]):
        raise ValueError("Unexpected Tempered Spirit Blade ribbon stops")
    key=np.zeros(24,dtype="<f4")
    key[0],key[15]=shape["HeadScale"],shape["ScalePlace1"]
    key[5]=100*shape["SizeScalar"][1]*shape["Width"][1]
    key[8],key[9]=100*shape["StretchDistance"][0],shape["ColorPlace1Ratio"]
    base_color=np.array(struct.unpack("<4B",struct.pack("<I",shape["Color"])))/255
    for indices,packed in (([1,2,3,4],shape["HeadColor"]),([6,7,10,11],shape["ColorPlace1"])):
        rgba=np.array(struct.unpack("<4B",struct.pack("<I",packed)))/255*base_color
        rgba[:3]*=np.sqrt(shape["ColorRate"]/100.)
        key[indices]=rgba
    key[12:15]=np.array(entry["Transform3D"]["LocalPosition"])*100
    key[16:20]=(1-pattern.bottom,pattern.left,pattern.bottom-pattern.top,pattern.right-pattern.left)
    key[23]=shape["AlphaRate"]*entry["TextureFilter"]["TexelAlphaRate"]
    # Reproject the isolated native 9020 head at three known camera depths.
    # The calibrated rates account for the source modifier and delayed lift.
    fit=json.loads(Path(__file__).with_name("tempered_silk_calibration.json").read_text(encoding="utf-8"))
    angular=entry["AngularVelocity3D"]
    modifier=entry["Transform3DModifier"]
    velocity=entry["Velocity3D"]
    spin=.5*(fit["minimum_spin_radians"]+fit["maximum_spin_radians"])
    radius_speed=angular["AddRadius"][0]*fit["radius_rate_scale"]
    acceleration=-velocity["GravityRate"][0]*fit["gravity_rate_scale"]
    velocity_delay=entry["Velocity3DDelayFrame"]["frameDelay"]
    key[13]=100*fit["initial_height_metres"]
    position=[]
    for age in range(appear+hold+fade):
        radius=angular["Radius"][0]+series(radius_speed,fit["radius_rate_coefficient"],age)
        yaw=fit["spin_direction"]*series(spin,modifier["unkn37"],age)
        lift=fit["drift_metres_per_frame"]*age+.5*acceleration*max(0,age-velocity_delay)**2
        position.append((radius*np.cos(yaw),lift,radius*np.sin(yaw)))
    position=np.array(position,dtype="<f4")*100
    header=struct.pack("<4s6I",b"TSL2",width,height,delay,appear,hold,fade)
    (output/"tempered_silk.bin").write_bytes(header+key.tobytes()+position.tobytes()+pixels.tobytes())
    with (output/"spirit_frames.h").open("a",encoding="ascii") as out:
        out.write(f"enum {{ tempered_silk_frames={delay+appear+hold+fade}, tempered_silk_fade={fade} }};\n")


def build_harvest_perimeter(dump, output, descriptors, bindings, decode):
    (provider, entry), = [(p, descriptors[k]) for p, k in bindings if p["ID"]==3001 and k[1]==9]
    shape = entry["TypeRibbonFollow"]
    angular = entry["AngularVelocity3D"]
    spawn = entry["Spawn"]
    if (spawn["MaxParticles"]!=1 or spawn["LoopNum"]!=[1,0] or
        provider["LoopFrame"]!=0 or provider["PlaySpeed"]!=1 or provider["RelationMotionSpeed"] or
        angular["RotationAxisX"]!=[0.,0.] or angular["RotationAxisZ"]!=[0.,0.] or
        angular["AddRotationAxisY"]!=[0.,0.] or angular["AddRadius"]!=[0.,0.] or
        shape["TextureRepeatNum"]!=0 or shape["ColorPlace1"]!=shape["ColorPlace2"] or
        shape["ScalePlace1"]!=shape["ScalePlace2"] or shape["ColorPlace1Ratio"]!=shape["ScalePlace1Ratio"]):
        raise ValueError("Unexpected 0070 outsideRing ribbon")
    uv_path = entry["UVSequence"]["UVSPath"].lower()+".7"
    uv = UvsFile()
    uv.read(read_dump(dump,[uv_path])[uv_path],7)
    pattern, = uv.sequences[0].patterns
    image = uv.textures[0].path.lower()+".28"
    pixels = texture(read_dump(dump,[image])[image],decode)
    pixels = np.ascontiguousarray(pixels[::-1].transpose(1,0,2))
    height,width = pixels.shape[:2]
    (output/"harvest_perimeter.rgba").write_bytes(struct.pack("<2I",width,height)+pixels.tobytes())

    appear,hold,fade = (entry["Life"][k][0] for k in ("AppearFrame","KeepFrame","VanishFrame"))
    birth = int(provider["DelayFrame"])+spawn["EmitterDelayFrame"][0]
    steps = angular["RotationAxisY"][0]*65536/(2*np.pi)
    # Match the existing 1301 terrain retarget: the 12.75 m mesh is the 20 m boundary.
    radius = angular["Radius"][0]*2000/12.75
    elevation = 100*entry["Transform3D"]["LocalPosition"][1]
    depth = [100*entry["FadeByDepth"][key] for key in ("NearStart","NearEnd","FarStart","FarEnd")]
    style = np.zeros(24)
    style[0],style[15] = shape["HeadScale"],shape["ScalePlace1"]
    style[5] = 100*shape["SizeScalar"][1]*shape["Width"][1]
    style[9] = shape["ColorPlace1Ratio"]
    for indices,packed in (([1,2,3,4],shape["HeadColor"]),([6,7,10,11],shape["ColorPlace1"])):
        rgba = np.array(struct.unpack("<4B",struct.pack("<I",packed)))/255
        rgba *= np.array(struct.unpack("<4B",struct.pack("<I",shape["Color"])))/255
        rgba[:3] *= np.sqrt(shape["ColorRate"]/100.)
        style[indices] = rgba
    style[16:20] = (1-pattern.bottom,pattern.left,pattern.bottom-pattern.top,pattern.right-pattern.left)
    style[23] = shape["AlphaRate"]*entry["TextureFilter"]["TexelAlphaRate"]

    def numbers(values):
        return ",".join(f"{value:.9f}f" for value in values)

    (output/"harvest_perimeter_keys.h").write_text(
        "/* EFX 0070 / outsideRing / 9. Generated by build_assets.py. */\n"
        f"enum {{ harvest_perimeter_birth={birth}, harvest_perimeter_appear={appear}, "
        f"harvest_perimeter_hold={hold}, harvest_perimeter_fade={fade} }};\n"
        f"static const float harvest_perimeter_geometry[3]={{{numbers((radius,elevation,steps))}}};\n"
        "#ifndef IAI_PERIMETER_GUEST\n"
        f"static const float harvest_perimeter_depth[4]={{{numbers(depth)}}};\n"
        f"static const float harvest_perimeter_style[24]={{{numbers(style)}}};\n"
        "#endif\n",encoding="ascii")
    print(f"Harvest Moon 0070: revolving ribbon starts at {birth}, lasts {appear+hold+fade} frames")


def build_sheathe_lights(dump, output, descriptors, bindings, decode):
    selected=[]
    for provider,key in bindings:
        group=provider["ID"]
        if group not in (10200,10201):continue
        entry=descriptors[key]
        spawn=entry["Spawn"]
        if group==10201 and key[1]==1 and spawn["MaxParticles"]==16:
            continue  # Small radial particles, omitted with the other secondary particles.
        if (provider["JointName"]!="_j001" or provider["RelationMotionSpeed"] or
            provider["PlaySpeed"]!=1 or spawn["MaxParticles"]!=1 or spawn["LoopNum"][0]!=1):
            raise ValueError("Unexpected Special Sheathe light provider")
        uv_path=entry["UVSequence"]["UVSPath"].lower()+".7"
        selected.append((provider,key[1],entry,uv_path))
    expected={(10200,2)} | {(10201,i) for i in (0,3,4,5,6,7)}
    if {(p["ID"],i) for p,i,_,_ in selected}!=expected:
        raise ValueError("Unexpected Special Sheathe main lights")
    patterns={}
    for path,raw in read_dump(dump,{r[3] for r in selected}).items():
        uv=UvsFile()
        uv.read(raw,7)
        pattern,=uv.sequences[0].patterns
        patterns[path]=(uv.textures[0].path.lower()+".28",pattern)
    images={path:texture(raw,decode) for path,raw in read_dump(dump,{p[0] for p in patterns.values()}).items()}
    width=max(im.shape[1] for im in images.values())
    height=sum(im.shape[0] for im in images.values())
    atlas=np.zeros((height,width,4),np.uint8)
    rects={}
    top=0
    for path,im in images.items():
        h,w=im.shape[:2]
        atlas[top:top+h,:w]=im
        rects[path]=(top,w,h)
        top+=h
    packets=[]
    duration={}
    for provider,index,entry,uv_path in selected:
        group=provider["ID"]
        shape,spawn,parent=(entry[k] for k in ("TypeBillboard3D","Spawn","ParentOptions"))
        delay=int(provider["DelayFrame"]+spawn["EmitterDelayFrame"][0])
        appear,hold,fade=(entry["Life"][k][0] for k in ("AppearFrame","KeepFrame","VanishFrame"))
        life=appear+hold+fade
        duration[group]=max(duration.get(group,0),delay+life)
        image,pattern=patterns[uv_path]
        top,w,h=rects[image]
        rect=np.array([pattern.left*w/width,(top+pattern.top*h)/height,
                       (pattern.right-pattern.left)*w/width,(pattern.bottom-pattern.top)*h/height])
        if index==6 and group==10201:
            # The second slender streak uses the same texture with different UV flags.
            rect[0]+=rect[2]
            rect[2]=-rect[2]
        base=np.zeros(16,dtype="<f4")
        base[6:8]=shape["Offset"]
        base[8]=shape["EdgeBlendRange"]
        base[12:15]=100*(np.array([provider["Offset"][a] for a in "xyz"])+entry["Transform3D"]["LocalPosition"])
        tint=np.array(struct.unpack("<4B",struct.pack("<I",shape["Color"])))/255
        exposure=.70 if group==10201 and parent["ParticleUseLocal"] else 1.
        tint[:3]*=np.sqrt(shape["ColorRate"]*exposure/16.)
        scale=entry["ScaleAnim"]
        keys=[]
        for age in range(life):
            scalar=shape["Rotation"][1]+series(scale["SizeScalarAdd"][0],scale["SizeScalarCoef"][0],age)
            sx=shape["SizeScalar"][1]+series(scale["SizeXAdd"][0],scale["SizeXAddCoef"][0],age)
            sy=shape["SizeX"][1]+series(scale["SizeYAdd"][0],scale["SizeYAddCoef"][0],age)
            if group==10201 and index in (5,6):
                # Keep the late streak thin through its visible source fade instead of collapsing it after one tick.
                sy=max(sy,shape["SizeX"][1]*.30)
            key=base.copy()
            key[0]=100*max(0,scalar)*max(0,sx)*provider["Scale"]["x"]
            key[5]=100*max(0,scalar)*max(0,sy)*provider["Scale"]["y"]
            if group==10201 and parent["ParticleUseLocal"]:
                # Match the rise from the compact flash to the screen-wide lens streak in the capture.
                key[0]*=np.interp(age+delay,(0,1,2,3,5,6),(.46,.52,.69,.80,1.,1.))
            color=tint.copy()
            color[3]*=min(1.,(age+1)/max(1,appear),(life-age)/max(1,fade))
            keys.append(np.concatenate((key,rect,color)).astype("<f4").tobytes())
        kind=1 if parent["ParticleUseLocal"] else 2
        packets.append(struct.pack("<4I",group,delay,life,kind|(index<<8))+b"".join(keys))
    (output/"sheathe.rgba").write_bytes(struct.pack("<2I",width,height)+atlas.tobytes())
    (output/"sheathe.timeline").write_bytes(struct.pack("<4sI",b"IST1",len(packets))+b"".join(packets))
    with (output/"spirit_frames.h").open("a",encoding="ascii") as out:
        out.write(f"static const unsigned char sheathe_frames[2]={{{duration[10200]},{duration[10201]}}};\n")


def build_foresight(dump, output, descriptors, bindings, decode):
    entries={k[1]:(p,descriptors[k]) for p,k in bindings if p["ID"]==300}
    if set(entries)!={4,5,6,7}:
        raise ValueError("Unexpected Foresight Slash 150/300 emitters")
    (flash_shell,)=[descriptors[k] for p,k in bindings if p["ID"]==310 and k[1]==3]
    (harvest_shell,)=[descriptors[k] for p,k in bindings if p["ID"]==3005 and k[1]==2]
    shells={300:entries[6][1],310:flash_shell,3005:harvest_shell}
    transition_shells={(p["ID"],k[1]):(p,descriptors[k]) for p,k in bindings
                       if (p["ID"],k[1]) in ((34030,6),(30360,3),(34500,3),(9000,2),(9001,2))}
    if transition_shells[9000,2][1]!=transition_shells[9001,2][1]:
        raise ValueError("Draw and sheath must use the same CutoutDi emitter")
    for group in (9000,9001):
        provider,_=transition_shells[group,2]
        if (provider["RelationChildId"],provider["RelationType"],provider["JointName"],provider["DelayFrame"],
            provider["RelationMotionSpeed"],provider["EndType"])!=(30,0,"",0.,False,0):
            raise ValueError(f"Unexpected weapon provider for EPV {group}")
    distance=entries[7][1]["FadeByDepth"]
    fade_depth=[100*distance[k] for k in ("NearStart","NearEnd","FarStart","FarEnd")]
    if any(descriptors[k]["FadeByDepth"]!=distance for p,k in bindings if p["ID"]==310):
        raise ValueError("Foresight flash uses a different depth curve")
    uv_paths={entry["UVSequence"]["UVSPath"].lower()+".7" for entry in
              (entries[4][1],entries[7][1],*shells.values())}
    uv={}
    for path,raw in read_dump(dump,uv_paths).items():
        u=UvsFile()
        u.read(raw,7)
        uv[path]=u
    images={p:texture(raw,decode) for p,raw in read_dump(dump,{u.textures[0].path.lower()+".28" for u in uv.values()}).items()}
    for path in {shell["UVSequence"]["UVSPath"].lower()+".7" for shell in shells.values()}:
        sheet=uv[path]
        texture_path=sheet.textures[0].path.lower()+".28"
        pixels=images[texture_path]=images[texture_path].copy()
        h,w=pixels.shape[:2]
        coverage=Image.new("1",(w,h))
        draw=ImageDraw.Draw(coverage)
        for pattern in sheet.sequences[0].patterns:
            draw.polygon([(round(u*w),round(v*h)) for u,v in pattern.cutout_uvs],fill=1)
        pixels[~np.asarray(coverage,dtype=bool)]=0
    width=max(im.shape[1] for im in images.values())
    height=sum(im.shape[0] for im in images.values())
    atlas=np.zeros((height,width,4),np.uint8)
    bounds={}
    top=0
    for path,im in images.items():
        h,w=im.shape[:2]
        atlas[top:top+h,:w]=im
        bounds[path]=(top,w,h)
        top+=h

    def rect(asset,frame):
        u=uv[asset["UVSequence"]["UVSPath"].lower()+".7"]
        patterns=u.sequences[0].patterns
        p=patterns[int(frame*asset["UVSequence"]["PlaySpeed"][0])%len(patterns)]
        top,w,h=bounds[u.textures[0].path.lower()+".28"]
        return (p.left*w/width,(top+p.top*h)/height,(p.right-p.left)*w/width,(p.bottom-p.top)*h/height)

    p,mist=entries[7]
    _,strands=entries[4]
    if any(e["ParentOptions"]["ParticleUseLocal"] for e in (mist,strands)) or p["JointName"]!="Cog" or p["RelationMotionSpeed"]:
        raise ValueError("Unexpected Foresight Slash attachment")
    def color(packed,gain):
        rgba=np.array(struct.unpack("<4B",struct.pack("<I",packed)))/255
        rgba[:3]*=np.sqrt(gain)
        return rgba

    shape=mist["TypeBillboard3D"]
    appear,hold,fade=(mist["Life"][n][0] for n in ("AppearFrame","KeepFrame","VanishFrame"))
    life=appear+hold+fade
    mist_delay=mist["Spawn"]["EmitterDelayFrame"][0]
    mist_end=mist_delay+life
    # Fit the mist to the pale part of the source palette. Scale its coverage
    # for GU's additive pass, which otherwise produces a dense purple patch.
    mist_tint=color(shape["Color"],shape["ColorRate"]/4.)
    pale=color(shape["ColorRange"],shape["ColorRate"]/4.)
    mist_tint[:3]+=(pale[:3]-mist_tint[:3])*.45
    mist_tint[3]*=.72
    keys=[]
    for age in range(life):
        scalar=shape["Rotation"][1]+series(mist["ScaleAnim"]["SizeScalarAdd"][0],mist["ScaleAnim"]["SizeScalarCoef"][0],age)
        key=np.zeros(16)
        key[0]=100*scalar*shape["SizeScalar"][1]
        key[5]=100*scalar*shape["SizeX"][1]
        key[13]=age*mist["Velocity3D"]["Speed"][0]
        tint=mist_tint.copy()
        tint[3]*=min(1.,(age+1)/appear,(life-age)/fade)
        keys.append(np.concatenate((key,rect(mist,age),tint)).astype("<f4").tobytes())
    packets=[struct.pack("<4I4f",300,mist_delay,life,1,*fade_depth)+b"".join(keys)]
    shape=strands["TypeRibbonFollow"]
    twist=strands["AngularVelocity3D"]
    velocity=strands["Velocity3D"]
    hold=strands["Life"]["KeepFrame"]
    fade=strands["Life"]["VanishFrame"][0]
    count=strands["Spawn"]["SpawnNum"][0]
    if count!=8 or shape["ColorPlace1"]!=shape["ColorPlace2"]:
        raise ValueError("Unexpected Foresight Slash strand profile")
    for number in range(count):
        rng=np.random.default_rng(300*32+number)
        def sample(pair):
            return pair[0]+rng.uniform(-pair[1],pair[1])
        base_angles=np.array([sample(twist["RotationAxis"+axis]) for axis in "XYZ"])
        spin=np.array([sample(twist["AddRotationAxis"+axis]) for axis in "XYZ"])
        radius=100*sample(twist["Radius"])
        radial_speed=sample(twist["AddRadius"])
        rise_speed=sample(velocity["Speed"])
        length=int(rng.integers(hold[0],hold[1]+1))+fade
        base=np.zeros(16)
        base[0],base[15]=shape["HeadScale"],shape["ScalePlace1"]
        base[5]=100*shape["SizeScalar"][1]*shape["Width"][1]
        base[8],base[9]=100*sample(shape["StretchDistance"]),shape["ColorPlace1Ratio"]
        base[[1,2,3,4]]=color(shape["HeadColor"],shape["ColorRate"]/100.)
        base[[6,7,10,11]]=color(shape["ColorPlace1"],shape["ColorRate"]/100.)
        keys=[]
        for age in range(length):
            angle=base_angles+series(spin,twist["AddRotationCoef"],age)
            radius_at_age=radius+series(radial_speed,twist["AddRadiusCoef"],age)
            pos=np.array([radius_at_age,0,0])@rotation(angle,twist["RotationOrder"])
            pos[1]+=series(rise_speed,velocity["SpeedCoef"][0],age)
            key=base.copy()
            key[12:15]=pos
            alpha=shape["AlphaRate"]*min(1.,(length-age)/fade)
            keys.append(np.concatenate((key,rect(strands,age),(1,1,1,alpha))).astype("<f4").tobytes())
        packets.append(struct.pack("<4I4f",300,0,length,2,*fade_depth)+b"".join(keys))

    # The same MSK4 emitter supplies the scene displacement and the specular rim.
    for group,shell in shells.items():
        shape=shell["TypeBillboard3D"]
        material=shell["Distortion"]
        life=shell["Life"]["VanishFrame"][0]
        signature=(life,shell["ParentOptions"]["ParticleUseLocal"],material["DistortionType"],
                   tuple(shell["Spawn"]["EmitterDelayFrame"]))
        if signature!=(12 if group==3005 else 8,0,1,(0,0)):
            raise ValueError(f"Unexpected CutoutDi emitter for EPV {group}: {signature!r}")
        layer_depth=[100*shell["FadeByDepth"][k] for k in ("NearStart","NearEnd","FarStart","FarEnd")]
        scale=shell["ScaleAnim"]
        tint=np.array(struct.unpack("<4B",struct.pack("<I",material["SpecularColor"])))/255
        tint[:3]*=2.**(material["SpecularIntensity"]-4.)
        keys=[]
        for age in range(life):
            scalar=shape["Rotation"][1]+series(scale["SizeScalarAdd"][0],scale["SizeScalarCoef"][0],age)
            key=np.zeros(16)
            key[0]=100*scalar*shape["SizeScalar"][1]
            key[5]=100*scalar*shape["SizeX"][1]
            key[2]=material["SpecularPower"]
            key[3]=material["Influence"]
            rgba=tint.copy()
            rgba[3]*=1.-age/life
            keys.append(np.concatenate((key,rect(shell,age),rgba)).astype("<f4").tobytes())
        packets.append(struct.pack("<4I4f",group,0,life,3,*layer_depth)+b"".join(keys))
    for group,index,joint in ((34030,6,"R_Arm_03"),(30360,3,"Cog"),(34500,3,""),(9000,2,"")):
        provider,shell=transition_shells[group,index]
        spawn,parent,material=(shell[name] for name in ("Spawn","ParentOptions","Distortion"))
        path=shell["UVSequence"]["UVSPath"].lower()+".7"
        scroll=group==34500
        blade=group==9000
        expected=(40,[9,9],1,2) if scroll else (0,[4,4],1,1) if blade else (0,[0,0],0,1)
        if (path!="vfx/mtu/tex_0004_cm_05_0052.uvs.7" or path not in uv or
                provider["JointName"]!=joint or provider["RelationMotionSpeed"]!=scroll or
                (scroll and parent["BoneName"]!="Cog") or any(provider["Offset"].values()) or
                (blade and (parent["BoneName"]!="_j100" or any(parent["RelationRot"]))) or
                (provider["DelayFrame"],spawn["EmitterDelayFrame"],parent["ParticleUseLocal"],material["DistortionType"])!=expected or
                spawn["SpawnNum"]!=[1,1] or spawn["LoopNum"]!=[1,0]):
            raise ValueError(f"Unexpected source optics for EPV {group}")
        origin=shell["Transform3D"]["LocalPosition"]
        if not np.allclose(origin,(0,.1 if scroll else 0,0)):
            raise ValueError(f"Unexpected source optics offset for EPV {group}")
        pattern,=uv[path].sequences[0].patterns
        top,w,h=bounds[uv[path].textures[0].path.lower()+".28"]
        atlas_rect=(pattern.left*w/width,(top+pattern.top*h)/height,
                    (pattern.right-pattern.left)*w/width,(pattern.bottom-pattern.top)*h/height)
        tint=effect_rgba(material["SpecularColor"])
        life,keys=particle_keys(shell,BODY_QUAD,np.random.default_rng(group),tint,lambda _: atlas_rect)
        if life!=(10 if scroll else 8):
            raise ValueError(f"Unexpected source optics lifetime for EPV {group}: {life}")
        values=np.frombuffer(keys,"<f4").reshape(life,24).copy()
        values[:,2]=material["SpecularPower"]
        values[:,3]=material["Influence"]
        # Preserve the source gain in the same destination-color blend as the other refractive surfaces.
        values[:,20:23]=tint[:3]*2.**material["SpecularIntensity"]
        depth=[0.,0.,0.,0.] if scroll else [100*shell["FadeByDepth"][name] for name in
                                           ("NearStart","NearEnd","FarStart","FarEnd")]
        delay=int(provider["DelayFrame"])+spawn["EmitterDelayFrame"][0]
        kind=4 if scroll else 3
        packets.append(struct.pack("<4I4f",group,delay,life,kind|(index<<8),*depth)+values.tobytes())
    (output/"foresight.rgba").write_bytes(struct.pack("<2I",width,height)+atlas.tobytes())
    (output/"foresight.timeline").write_bytes(struct.pack("<4sI",b"SAC1",len(packets))+b"".join(packets))
    with (output/"spirit_frames.h").open("a",encoding="ascii") as out:
        flash_life=flash_shell["Life"]["VanishFrame"][0]
        out.write(f"enum {{ foresight_mist_delay={mist_delay}, foresight_catch_frames={mist_end}, foresight_flash_frames={flash_life} }};\n")


def slash_mesh_keys(provider, entry, mode, atlas_rect, *, authored_order=False):
    shape, transform = (entry[k] for k in ("TypeMesh", "Transform3D"))
    material = {p["PropertyNameUTF8Hash"]:struct.unpack("<4f",bytes(p["rawValue"]))
                for p in shape["properties"]}
    clip = entry.get("TypeMeshClip")
    delay = int(provider["DelayFrame"]+entry["Spawn"]["EmitterDelayFrame"][0])
    ramp, hold, fade = (entry["Life"][key][0] for key in ("AppearFrame", "KeepFrame", "VanishFrame"))
    life = ramp+hold+fade
    origin = np.array([provider["Offset"][axis] for axis in "xyz"])*100
    attachment = rotation(np.radians([provider["Rotation"][axis] for axis in "xyz"]),
                          provider["RotationOrder"] if authored_order else 0)
    attachment = np.diag([provider["Scale"][axis] for axis in "xyz"]) @ attachment
    local_rotation = rotation(transform["LocalRotation"], transform["RotationOrder"] if authored_order else 0)
    shape_order = shape["RotationOrder"] if authored_order else 0
    scale = entry.get("ScaleAnim", {})
    turn = entry.get("RotateAnim", {})
    velocity = entry.get("Velocity3D", {})
    direction = np.array([velocity.get("DirectionVector"+axis, [0.])[0] for axis in "XYZ"])
    tint = np.array(struct.unpack("<4B",struct.pack("<I",shape["Color"])),dtype=float)/255
    tint[:3] *= np.sqrt(max(0.,material[3856540929][2])/36.)
    keys = []
    if mode=="dividing":
        track = clip["clipData"]
        if [p["mdfPropertyHash"] for p in track["mdfProperties"]] != [4240880131]:
            raise ValueError("Expected the V_Offset track for the dividing mesh")
        times = [k["frameTime"] for k in track["frames"]]
        values = [k["value"] for k in track["frames"]]
    for age in range(life):
        scale_age = max(0,age-entry.get("ScaleAnimDelayFrame", {}).get("frameDelay",0))
        turn_age = max(0,age-entry.get("RotateAnimDelayFrame", {}).get("frameDelay",0))
        axes = [shape["Scale"+ax][0]+series(scale.get("Size"+ax+"Add",[0.])[0],
                scale.get("Size"+ax+"AddCoef",[1.])[0],scale_age) for ax in "XYZ"]
        angle = [shape["Rotation"+ax][0]+series(turn.get("RotationAdd"+ax, [0.])[0],
                 turn.get("RotationCoef"+ax,[1.])[0],turn_age) for ax in "XYZ"]
        size = shape["ScaleMultiplier"][0]+series(scale.get("SizeScalarAdd",[0.])[0],
                                                   scale.get("SizeScalarCoef",[1.])[0],scale_age)
        local = np.eye(4)
        local[:3,:3] = (np.diag(100*size*np.array(axes)*transform["LocalScale"]) @ rotation(angle,shape_order)
                        @ local_rotation @ attachment)
        travel = series(velocity.get("Speed",[0.])[0],velocity.get("SpeedCoef",[1.])[0],age)
        local[3,:3] = origin+(100*np.array(transform["LocalPosition"])+direction*travel) @ attachment
        if mode=="dividing":
            u_speed,v_speed,u_scale,v_scale=material[683451600]
            rect = (material[1800331099][2]+age*u_speed/60,
                    np.interp(age,times,values)+age*v_speed/60,u_scale,v_scale)
        elif mode=="edge":
            rect = (material[1800331099][2],material[4240880131][2],*material[683451600][2:])
        else:
            phase = pattern_phase(clip,age) if clip else age*material[3566757847][2]
            tile = int(phase)%4
            width,height=atlas_rect
            rect = (tile*width/4,0,width/4,height)
        color = tint.copy()
        color[3] *= min(1.,(age+1)/max(1,ramp),(life-age)/max(1,fade))
        keys.append(np.concatenate((local.flatten(),rect,color)).astype("<f4").tobytes())
    return delay,life,b"".join(keys)


def build_spirit(dump, output, descriptors, bindings, decode, atlas_rect):
    ids = {*range(10, 28), 30}
    emitters = [(e, descriptors[key]) for e, key in bindings
                if e["ID"] in ids and "TypeMesh" in descriptors[key]]
    if len(emitters) != len(ids) or {e["ID"] for e, _ in emitters} != ids:
        raise ValueError("Expected one original mesh emitter for each Spirit slash")
    resources = read_dump(dump, [DIVIDING_MESH, DIVIDING])
    vertices, indices = geometry(resources[DIVIDING_MESH])
    write_mesh(output/"spirit.meshbin", vertices, indices, texture(resources[DIVIDING], decode))
    packets, frames_by_epv, world_space = [], {}, []
    for provider, entry in sorted(emitters, key=lambda pair: pair[0]["ID"]):
        epv = provider["ID"]
        if (provider["JointName"] != "Cog" or provider["UnparentFrame"] != 7
                or provider["RelationMotionSpeed"] or provider["PlaySpeed"] != 1
                or provider["EndType"] != 1 or provider["ActionOnProviderDestroy"] != 1):
            raise ValueError(f"Unexpected attachment for Spirit slash {epv}")
        shape=entry["TypeMesh"]
        path = shape["MeshPath"].lower()+".2008058288"
        image = shape["texPaths"][0].lower()+".28"
        if (path, image) not in ((TRAIL_MESH, TRAIL), (DIVIDING_MESH, DIVIDING)):
            raise ValueError(f"Unexpected mesh and texture pair for Spirit slash {epv}")
        dividing = path == DIVIDING_MESH
        if not entry["ParentOptions"]["ParticleUseLocal"]:
            world_space.append(epv)
        delay,life,keys=slash_mesh_keys(provider,entry,"dividing" if dividing else "arc",atlas_rect)
        packets.append(struct.pack("<4I",epv,delay,life,int(dividing))+keys)
        frames_by_epv[epv] = delay+life
    (output/"spirit.timeline").write_bytes(struct.pack("<4sI",b"IAT3",len(packets))+b"".join(packets))
    lines = [f"    [{epv}]={life}," for epv,life in frames_by_epv.items()]
    (output/"spirit_frames.h").write_text("static const unsigned char spirit_frames[31]={\n"
                                          +"\n".join(lines)+"\n};\n"
                                          +"static const unsigned char spirit_world_space[31]={\n"
                                          +"".join(f"    [{epv}]=1,\n" for epv in world_space)+"};\n",encoding="ascii")
    print(f"Spirit slashes: {len(packets)} source mesh emitters")


def build_sacred(dump, output, descriptors, bindings, decode, atlas_rect):
    edge_mesh=MTU+"mesh_0004_cm_10_1114.mesh.2008058288"
    uv_path=MTU+"tex_0004_cm_04_0001.uvs.7"
    resources=read_dump(dump,[edge_mesh,FLASH,uv_path])
    vertices,indices=geometry(resources[edge_mesh])
    write_mesh(output/"sacred.meshbin",vertices,indices,texture(resources[FLASH],decode))
    uv=UvsFile()
    uv.read(resources[uv_path],7)
    pattern,=uv.sequences[0].patterns
    if uv.textures[0].path.lower()+".28"!=FLASH:
        raise ValueError("Unexpected Sacred Sheathe flash texture")
    flash_rect=(pattern.left,pattern.top,pattern.right-pattern.left,pattern.bottom-pattern.top)
    layers=[]
    frames_by_epv={}
    seen=set()
    for provider,key in bindings:
        epv=provider["ID"]
        if not 550<=epv<=553:continue
        entry=descriptors[key]
        if (provider["JointName"]!="Cog" or provider["UnparentFrame"]!=7 or
            provider["RelationMotionSpeed"] or provider["PlaySpeed"]!=1 or
            not entry["ParentOptions"]["ParticleUseLocal"]):
            raise ValueError(f"Unexpected Sacred Sheathe attachment {epv}/{key[1]}")
        if "TypeMesh" in entry:
            shape=entry["TypeMesh"]
            path=shape["MeshPath"].lower()+".2008058288"
            image=shape["texPaths"][0].lower()+".28"
            if (path,image) not in ((TRAIL_MESH,TRAIL),(edge_mesh,FLASH)):
                raise ValueError(f"Unexpected Sacred Sheathe mesh and texture {epv}/{key[1]}")
            kind=int(path==edge_mesh)
            delay,life,keys=slash_mesh_keys(provider,entry,"edge" if kind else "arc",atlas_rect,authored_order=True)
        elif "TypeBillboard3D" in entry and epv==550:
            if entry["UVSequence"]["UVSPath"].lower()+".7"!=uv_path:
                raise ValueError("Unexpected Sacred Sheathe flash UV")
            kind=2
            shape=entry["TypeBillboard3D"]
            delay=int(provider["DelayFrame"]+entry["Spawn"]["EmitterDelayFrame"][0])
            hold=entry["Life"]["KeepFrame"][0]
            fade=entry["Life"]["VanishFrame"][0]
            life=hold+fade
            tint=np.array(struct.unpack("<4B",struct.pack("<I",shape["Color"])),dtype=float)/255
            keyframe=np.eye(4)
            keyframe[0,0]=100*shape["Rotation"][1]*shape["SizeScalar"][1]
            keyframe[1,1]=100*shape["Rotation"][1]*shape["SizeX"][1]
            keyframe[2,0]=shape["EdgeBlendRange"]
            keyframe[3,:3]=np.array(entry["Transform3D"]["LocalPosition"])*100
            blink=entry["Blink"]
            frames=[]
            for age in range(life):
                color=tint.copy()
                # Deterministic nominal sample of the source blink frequency and duty.
                phase=(age*blink["HighFrequency"][0]/60)%1
                level=blink["MaxRate"] if phase<blink["HighFrequencyWidth"][0] else blink["MinRate"]
                color[3]*=level*min(1.,(life-age)/max(1,fade))
                frames.append(np.concatenate((keyframe.flatten(),flash_rect,color)).astype("<f4").tobytes())
            keys=b"".join(frames)
        else:
            continue
        distance=entry.get("FadeByDepth",{})
        fade_by_depth=[100*distance.get(name,0) for name in ("NearStart","NearEnd","FarStart","FarEnd")]
        layers.append(struct.pack("<4I4f",epv,delay,life,kind,*fade_by_depth)+keys)
        seen.add((epv,kind))
        frames_by_epv[epv]=max(frames_by_epv.get(epv,0),delay+life)
    if seen!={(550,0),(550,1),(550,2),(551,0),(552,0),(553,0)} or len(layers)!=6:
        raise ValueError("Unexpected visible Sacred Sheathe layers")
    (output/"sacred.timeline").write_bytes(struct.pack("<4sI",b"SAC1",len(layers))+b"".join(layers))
    with (output/"spirit_frames.h").open("a",encoding="ascii") as header:
        header.write("static const unsigned char sacred_frames[4]={"+",".join(str(frames_by_epv[n]) for n in range(550,554))+"};\n")
    print(f"Sacred Sheathe: {len(layers)} source emitters, {len(vertices)} supplementary mesh vertices")


def build_water_cut(dump, output, descriptors, bindings, decode):
    (provider, entry), = [(p, descriptors[k]) for p,k in bindings
                         if p["ID"]==14000 and "TypeMesh" in descriptors[k]]
    shape=entry["TypeMesh"]
    mesh=shape["MeshPath"].lower()+".2008058288"
    image=shape["texPaths"][0].lower()+".28"
    if (provider["JointName"]!="root" or provider["UnparentFrame"]!=7 or
        provider["RelationMotionSpeed"] or provider["PlaySpeed"]!=1 or
        not entry["ParentOptions"]["ParticleUseLocal"]):
        raise ValueError("Unexpected Water Moon cut attachment")
    material={prop["PropertyNameUTF8Hash"]:struct.unpack("<4f",bytes(prop["rawValue"]))
              for prop in shape["properties"]}
    if (shape["MaterialPath"]!="vfx/shader/mesh_0004_cm_10_0010_00.mdf2" or
        material[3869964522][2]!=2 or material[659121308][0]!=1):
        raise ValueError("Unexpected Water Moon alpha power or vertex alpha override")
    resources=read_dump(dump,[mesh,image])
    vertices,indices=geometry(resources[mesh])
    write_mesh(output/"water_cut.meshbin",vertices,indices,texture(resources[image],decode))
    delay,life,keys=slash_mesh_keys(provider,entry,"edge",None,authored_order=True)
    distance=entry["FadeByDepth"]
    fade=[100*distance[name] for name in ("NearStart","NearEnd","FarStart","FarEnd")]
    (output/"water_cut.timeline").write_bytes(struct.pack("<4sI4I4f",b"SAC1",1,14000,delay,life,1,*fade)+keys)
    with (output/"spirit_frames.h").open("a",encoding="ascii") as header:
        header.write(f"enum {{ water_cut_frames={delay+life} }};\n")
    print(f"Water Moon cut: {len(vertices)} vertices, {life} frames")


def harvest_boundary_strip(raw):
    """Keep the thin outer material legible when projected below one pixel."""
    width, height = 128, 8
    if len(raw) != width * height * 4:
        raise ValueError("Unexpected Harvest Moon boundary strip")
    rgba = bytearray(raw)
    # Preserve the source tint and angular pattern. Spread its narrow
    # centre across the existing mesh, with a soft edge on either side.
    profile = (0.15, 0.45, 0.80, 1., 1., 0.80, 0.45, 0.15)
    for x in range(width):
        column = [4 * (row * width + x) + 3 for row in range(height)]
        peak = min(255, 3 * max(raw[i] for i in column))
        for i, weight in zip(column, profile):
            rgba[i] = round(peak * weight)
    return bytes(rgba)


def build(dump, output):
    output.mkdir(parents=True, exist_ok=True)
    resources = read_dump(dump, [TRAIL_MESH, TRAIL])
    vertices, indices = geometry(resources[TRAIL_MESH])
    with TemporaryDirectory() as folder:
        descriptors, bindings = source(dump, Path(folder), common_program=(360,4020,4030,4500),
                                       weapon_program=(*range(550,554),*range(2000,2003),*range(2010,2013),2020,2021), weapon_shell=(11,))
    rows = [dict(epv=e["ID"], provider=e, path=key[0], entry=key[1], attributes=descriptors[key])
            for e, key in bindings if e["ID"] in (100, 310, 500)]
    if sum(row["epv"] == 500 for row in rows) != 3:
        raise ValueError("Expected three main slash emitters")
    with TemporaryDirectory() as tmp:
        decoder = astc_decoder(Path(tmp))
        try:
            main_texture = texture(resources[TRAIL], decoder)
            pixels, timeline = bake(rows, dump, read_dump, lambda raw: texture(raw, decoder), main_texture)
            build_water(dump,output,descriptors,bindings,decoder)
            build_tempered(dump,output,descriptors,bindings,decoder)
            atlas_rect=(main_texture.shape[1]/pixels.shape[1],main_texture.shape[0]/pixels.shape[0])
            build_spirit(dump,output,descriptors,bindings,decoder,atlas_rect)
            build_spirit_halo(output,vertices)
            build_sacred(dump,output,descriptors,bindings,decoder,atlas_rect)
            build_water_cut(dump,output,descriptors,bindings,decoder)
            build_tempered_silk(dump,output,descriptors,bindings,decoder)
            build_sheathe_lights(dump,output,descriptors,bindings,decoder)
            build_foresight(dump,output,descriptors,bindings,decoder)
            build_scroll_light(dump,output,descriptors,bindings,decoder)
            build_aiki_success(dump,output,descriptors,bindings,decoder)
            build_sacred_charge(dump,output,descriptors,bindings,decoder)
            build_sacred_release(dump,output,descriptors,bindings,decoder)
            build_sacred_close(dump,output,descriptors,bindings,decoder)
            build_sacred_sheathe(dump,output,descriptors,bindings,decoder)
            build_harvest_cast(dump,output,descriptors,bindings,decoder,geometry,write_mesh)
            build_harvest_touch(dump,output,descriptors,bindings,decoder)
            build_harvest_perimeter(dump,output,descriptors,bindings,decoder)
            strips = Path(tmp) / "harvest-strips"
            build_ribbons(dump, decoder, strips)
            inner, outer, cast = [(strips / f"rise_harvest_{name}.rgba").read_bytes()
                                  for name in ("inner", "outer", "cast")]
            (output / "harvest.rgba").write_bytes(inner + harvest_boundary_strip(outer) + cast)
            build_weapon_ribbons(dump,output,descriptors,bindings,decoder)
            build_cut_flashes(dump,output,descriptors,bindings,decoder)
        finally:
            _ctypes.FreeLibrary(decoder.__self__._handle if hasattr(decoder, "__self__") else decoder._objects["0"]._handle)
    h,w = pixels.shape[:2]
    target = output / "iai.meshbin"
    write_mesh(target,vertices,indices,pixels)
    (output/"iai.timeline").write_bytes(timeline)
    (output/"emitters.json").write_text(json.dumps(rows, ensure_ascii=False, indent=2),encoding="utf8")
    print(f"{len(vertices)} vertices, {len(indices)//3} triangles, {w}x{h} RGBA, {len(rows)} emitters")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--dump", type=Path, required=True)
    args = parser.parse_args()
    build(args.dump.resolve(), args.output.resolve())
    for shader in ("slash.vert", "slash.frag", "refraction.frag"):
        (args.output / shader).write_bytes((Path(__file__).resolve().parent.parent / shader).read_bytes())


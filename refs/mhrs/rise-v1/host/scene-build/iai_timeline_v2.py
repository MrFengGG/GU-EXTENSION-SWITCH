"""Bake the selected Sunbreak emitter transforms and UV rectangles on their 60 Hz source clock."""
import math
import struct
import numpy as np
from file_handlers.uvs.uvs_file import UvsFile

def rotation(angles, order=0):
    x,y,z=angles
    cx,cy,cz=np.cos(angles); sx,sy,sz=np.sin(angles)
    rx=np.array([[1,0,0],[0,cx,sx],[0,-sx,cx]])
    ry=np.array([[cy,0,-sy],[0,1,0],[sy,0,cy]])
    rz=np.array([[cz,sz,0],[-sz,cz,0],[0,0,1]])
    matrices=(rx,ry,rz)
    first,second,third=((0,1,2),(1,2,0),(2,0,1),(2,1,0),(1,0,2),(0,2,1))[order]
    return matrices[first]@matrices[second]@matrices[third]

def series(delta, coef, n):
    if n<=0:return 0
    return delta*n if abs(coef-1)<1e-6 else delta*(1-coef**n)/(1-coef)

def pattern_phase(clip, age):
    # Integral of the source material's linearly changing PatternSpeed.
    data=clip["clipData"]
    if len(data["clips"])!=1 or data["mdfProperties"][0]["mdfPropertyHash"]!=3566757847:
        raise ValueError("Unsupported mesh material track")
    phase=0.
    frames=data["frames"]
    for left,right in zip(frames,frames[1:]):
        span=right["frameTime"]-left["frameTime"]
        dt=min(span,max(0,age-left["frameTime"]))
        phase+=dt*(left["value"]+.5*(right["value"]-left["value"])*dt/span)
    return phase+max(0,age-frames[-1]["frameTime"])*frames[-1]["value"]

def bake(rows, dump, read, decode, mesh_tex):
    uv_paths={r["attributes"]["UVSequence"]["UVSPath"].lower()+".7" for r in rows if "UVSequence" in r["attributes"]}
    uv={}
    for path,raw in read(dump,uv_paths).items():
        u=UvsFile()
        u.read(raw,7)
        uv[path]=u
    tex_paths={u.textures[0].path.lower()+".28" for u in uv.values()}
    images={"mesh":mesh_tex,**{p:decode(raw) for p,raw in read(dump,tex_paths).items()}}
    width=max(im.shape[1] for im in images.values())
    height=sum(im.shape[0] for im in images.values())
    atlas=np.zeros((height,width,4),np.uint8)
    rects={}
    top=0
    for name,im in images.items():
        h,w=im.shape[:2]
        atlas[top:top+h,:w]=im
        rects[name]=np.array([0,top/height,w/width,h/height])
        top+=h
    packets=[]
    for row in rows:
        a=row["attributes"]; group=row["epv"]
        kind=next(k for k in a if k in ("TypeBillboard3D","TypeRibbonFollow","TypeMesh"))
        shape=a[kind]; mesh=kind=="TypeMesh"; ribbon=kind=="TypeRibbonFollow"
        if group==310 and a["EffectShader"]["shaderPath"].endswith("CutoutDi.vsdf"):
            continue
        tr=a["Transform3D"]; spawn=a["Spawn"]
        color=np.array(struct.unpack("<4B",struct.pack("<I",shape["Color"])))/255
        if not mesh:
            u=uv[a["UVSequence"]["UVSPath"].lower()+".7"]; patterns=u.sequences[0].patterns
        for instance in range(min(spawn["MaxParticles"],max(spawn["LoopNum"][0],1))):
            delay=spawn["EmitterDelayFrame"][0]+instance*spawn["IntervalFrame"][0]
            rng=np.random.default_rng(group*65536+row["entry"]*128+instance)
            # Integer lifetime fields contain inclusive endpoints, unlike the
            # floating motion pairs (nominal, variation). Equal bounds are exact.
            spans=[a["Life"][k] for k in ("AppearFrame","KeepFrame","VanishFrame")]
            if mesh:
                ramp,hold,fade=(max(pair) for pair in spans)
            else:
                ramp,hold,fade=(int(rng.integers(lo,hi+1)) if hi!=lo else lo for lo,hi in spans)
            life=ramp+hold+fade
            entry=row["entry"] if group==100 else 0
            charge_color=color
            if entry==1:
                endpoint=np.array(struct.unpack("<4B",struct.pack("<I",shape["ColorRange"])))/255
                # The orange-red end of this range matches MOT155 in the reference.
                charge_color=.42*color+.58*endpoint
            # Repeatable samples of the authored variations for A/B captures.
            def varied(pair):
                return pair[0]+rng.uniform(-1.,1.)*pair[1]
            velocity=a.get("Velocity3D",{})
            speed0=varied(velocity.get("Speed",[0,0]))
            emission=a.get("EmitterShape3D",{})
            origin=np.array([varied(emission.get("Range"+k,[0,0])) for k in "XYZ"])*100
            angular=a.get("AngularVelocity3D",{})
            angles0=np.array([varied(angular.get("RotationAxis"+k,[0,0])) for k in "XYZ"])
            spin=[varied(angular.get("AddRotationAxis"+k,[0,0])) for k in "XYZ"]
            radius0=varied(angular.get("Radius",[0,0]))*100
            dr=varied(angular.get("AddRadius",[0,0]))
            if not mesh and not ribbon:
                angle0=varied([shape["EdgeBlendRange"],shape["Rotation"][0]])
                scalar0=varied([shape["Rotation"][1],shape["SizeScalar"][0]])
                width0=varied([shape["SizeScalar"][1],shape["SizeX"][0]])
                height0=varied([shape["SizeX"][1],shape["SizeY"][0]])
            frames=[]
            for t in range(life):
                mat=np.eye(4)
                pattern_finished=False
                span=max(0,t-a.get("ScaleAnimDelayFrame",{}).get("frameDelay",0))
                scale=a.get("ScaleAnim",{})
                growth=[series(scale.get("Size"+axis+"Add",[0])[0],scale.get("Size"+axis+"AddCoef",[1])[0],span) for axis in "XYZ"]
                pos=np.array(tr["LocalPosition"])*100
                if mesh:
                    axes=np.array([shape["Scale"+ax][0] for ax in "XYZ"])+growth
                    angles=np.array([shape["Rotation"+ax][0] for ax in "XYZ"])
                    rot=a.get("RotateAnim",{})
                    steps=max(0,t-a.get("RotateAnimDelayFrame",{}).get("frameDelay",0))
                    angles += [series(rot.get("RotationAdd"+ax,[0])[0],rot.get("RotationCoef"+ax,[1])[0],steps) for ax in "XYZ"]
                    mat[:3,:3]=np.diag(100*np.array(tr["LocalScale"])*axes*shape["ScaleMultiplier"][0])@rotation(angles)@rotation(tr["LocalRotation"])
                    speed=shape["PlaySpeed"][0]
                    if "TypeMeshClip" in a:
                        phase=pattern_phase(a["TypeMeshClip"],t)
                    else:phase=t*speed
                    pat=int(phase)%4
                    rect=np.array([pat/4,0,.25,1])
                    image="mesh"
                else:
                    # Rise packed billboard ranges start one float before the
                    # generic REasy pair labels. Keep nominal axes separate.
                    if ribbon:
                        size=shape["SizeScalar"][1]
                        sx=sy=shape["Width"][1]
                    else:
                        size,sx,sy=scalar0,width0,height0
                    size+=series(scale.get("SizeScalarAdd",[0])[0],scale.get("SizeScalarCoef",[1])[0],span)
                    mat[0,0]=max(0,sx+growth[0])*max(0,size)*100
                    mat[1,1]=max(0,sy+growth[1])*max(0,size)*100
                    if group==310:
                        # GU camera fit for the side-view capture. Keep the source growth curve.
                        mat[0,0]*=0.42 if row["entry"]==1 else 0.78
                        mat[1,1]*=0.82
                    if entry:
                        # Fit the visible sprite footprint to the GU skeleton and lens.
                        scale_fit=(.78,.93,.55,.56,.82)[entry-1]
                        mat[0,0]*=scale_fit
                        mat[1,1]*=scale_fit
                    vel=a.get("Velocity3D",{})
                    direction=np.array([vel.get("DirectionVector"+k,[0])[0] for k in "XYZ"])
                    pos+=origin+direction*series(speed0,vel.get("SpeedCoef",[1])[0],t)
                    if group==100 and not ribbon:
                        parent=a["ParentOptions"]
                        mat[2,2]=int(any(parent["RelationRot"]))
                        mat[2,1]=parent["ConstReleaseFrame"][0]
                        mat[0,1]=parent["ConstFrame"][0]
                        correction=a.get("AlphaCorrection",{})
                        mat[0,2]=correction.get("LowPass",0.)
                        mat[0,3]=correction.get("HighPass",0.)
                        # Retarget the Rise Cog-to-torso offset to the GU skeleton.
                        mat[1,0]=24. if entry in (1,2) else 0.
                    if angular:
                        angles=angles0+[series(v,angular["AddRotationCoef"],t) for v in spin]
                        radius=radius0+series(dr,angular["AddRadiusCoef"],t)
                        pos+=np.array([radius,0.,0.])@rotation(angles)
                    rot=a.get("RotateAnim",{})
                    mat[2,0]=(0 if ribbon else angle0)+series(rot.get("RotationAddX",[0])[0],rot.get("RotationCoefX",[1])[0],t)
                    if ribbon:
                        mat[2,0]=100*shape["StretchDistance"][0]
                        assert shape["ColorPlace1"]==shape["ColorPlace2"]
                        assert shape["HeadScale"]==shape["ScalePlace1"]==shape["ScalePlace2"]==1
                        mat[2,1]=shape["ColorPlace1Ratio"]
                        for indices,packed in [([1,2,3,4],shape["HeadColor"]),([6,7,10,11],shape["ColorPlace1"])]:
                            rgba=np.array(struct.unpack("<4B",struct.pack("<I",packed)))/255
                            # Fit the composited Rise ribbon against the capture.
                            # Its raw blue stop reads as blue in GU's additive pass.
                            warm=np.array([1.,.26,.17])*max(rgba[:3])
                            rgba[:3]=(.10*rgba[:3]+.90*warm)*.36
                            mat.flat[indices]=rgba
                    anim=a["UVSequence"]
                    first=0
                    if entry==1:
                        # Compare a deterministic start from each authored candidate.
                        assert anim["Flags"]==2 and anim["PatternNo"]==[8,9] and len(patterns)==32
                        first=anim["PatternNo"][instance%2]
                    tile=first+int(t*anim["PlaySpeed"][0])
                    if entry==1:
                        pattern_finished=tile>=len(patterns)
                        tile=min(tile,len(patterns)-1)
                    elif entry in (2,5):
                        # Approximate the source breakup within the established
                        # sprite bounds. Tiles 24–27 fragment, then the atlas
                        # forms a dense arc again. Let the last fragments fade.
                        assert len(patterns)==32 and anim["PatternNo"]==[0,1]
                        tile=min(tile,27)
                    pat=patterns[tile%len(patterns)]
                    rect=np.array([pat.left,pat.top,pat.right-pat.left,pat.bottom-pat.top])
                    image=u.textures[0].path.lower()+".28"
                mat[3,:3]=pos

                bounds=rects[image]
                rect[:2]=bounds[:2]+rect[:2]*bounds[2:]
                rect[2:]=rect[2:]*bounds[2:]
                tint=charge_color.copy()
                if mesh:
                    tint[:3]*=min(5,math.sqrt(shape.get("ColorRate",1)))
                else:
                    # The neck flash has two additive cutout layers before GU bloom.
                    # Shared exposure preserves their 100:200 source ratio.
                    exposure=1/36. if group==310 else (1/69.,1/62.,1/220.,1/66.,1/63.)[entry-1]
                    tint[:3]*=shape.get("ColorRate",1)*exposure
                tint[3]*=min(1,(t+1)/max(1,ramp),(life-t)/max(1,fade))
                if pattern_finished:
                    tint[3]=0.
                if group==310:
                    # Six action frames, with the measured blue lobe falling away at the end.
                    tint[3]*=(.75,1.,.92,.72,.48,.24)[t]
                frames.append(np.concatenate((mat.flatten(),rect,tint)).astype("<f4").tobytes())
            kind=0 if mesh else 2 if ribbon else 1
            packets.append(struct.pack("<4I",group,delay,life,kind|(entry<<8))+b"".join(frames))
    return atlas,struct.pack("<4sI",b"IAT3",len(packets))+b"".join(packets)


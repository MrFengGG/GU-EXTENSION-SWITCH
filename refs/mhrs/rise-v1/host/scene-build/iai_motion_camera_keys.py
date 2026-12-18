"""Read MOT155's authored camera trigger keys with the project's REasy CLIP reader."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from import_rise_longsword_fx import read_dump

MOTION="player/mot/plw_longsword_100.motlist.528"

def source_keys(path):
    env=dict(os.environ, PYTHONIOENCODING="utf-8")
    result=subprocess.run([sys.executable,"-B","-m","tools","clip","dump",str(path),"--motion","155","--json"],
                          env=env,check=True,capture_output=True,encoding="utf8")
    motion=json.loads(result.stdout)["motions"][0]
    if motion["fps"]!=60 or motion["name"]!="plw_LongSword_100_155":raise ValueError("Unexpected motion")
    seq=next(s for s in motion["sequences"] if s["category"]=="EXTRA_0")
    tracks={n["name"].split("_")[-2]:n for n in seq["tree"]["children"] if n["name"].startswith("snow.camera.PlayerMotionCameraTrack_")}
    rows={}
    for name,value_name in (("FOV","_FovAdd"),("CameraOffset","_CameraOfsAdd")):
        props={p["name"]:p for p in tracks[name]["properties"]}
        keys=lambda p:{k["frame"]:k["value"] for k in p["keys"]}
        value=props[value_name]
        values=keys(value) if name=="FOV" else {f:[keys(c)[f] for c in value["children"]] for f in keys(props["_Time"])}
        rows[name]=[dict(frame=f,time=t,value=values[f],curve=keys(props["_CurveType"])[f]) for f,t in keys(props["_Time"]).items()]
        for f in values:
            if not keys(props["_Enable"])[f] or any(keys(props[p])[f] for p in ("_IsAimModeOnly","_IsNoAimModeOnly","_IsNearGroundCancel")):
                raise ValueError("Camera trigger conditions changed")
    return rows

def build_camera_header(output, dump):
    with TemporaryDirectory() as temp:
        path=Path(temp)/Path(MOTION).name
        path.write_bytes(read_dump(dump,[MOTION])[MOTION])
        keys=source_keys(path)
    rows=[]
    if len(keys["FOV"])!=2 or len(keys["CameraOffset"])!=2:raise ValueError("Unexpected number of camera triggers")
    for fov,pos in zip(keys["FOV"],keys["CameraOffset"],strict=True):
        if any(fov[k]!=pos[k] for k in ("frame","time","curve")) or pos["value"][:2]!=[0,0] or fov["curve"]!="InOutSine":
            raise ValueError("Unsupported paired camera tracks")
        rows.append((fov["frame"],fov["time"],fov["value"],pos["value"][2]))
    if rows[1][2:]!=(0,0):raise ValueError("Camera tracks did not request a reset")
    output.mkdir(exist_ok=True,parents=True)
    (output/"iai_camera_keys.h").write_text("static const float iai_camera_keys[2][4]={\n"+",\n".join("    {"+",".join(f"{v:.8f}f" for v in row)+"}" for row in rows)+"\n};\n",encoding="ascii")
    (output/"iai_camera_keys.json").write_text(json.dumps(keys,indent=2),encoding="utf8")
if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--dump", type=Path, required=True)
    args = parser.parse_args()
    build_camera_header(args.output, args.dump)


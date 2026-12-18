"""Read source EPV groups and their emitter attributes using REasy."""
import os
from pathlib import Path
from types import SimpleNamespace

from file_handlers.efx.format_registry import read_efx
from file_handlers.efx.inspection import document_data
from file_handlers.uvs.uvs_file import UvsFile
from tools.cli.formats.rsz import query

from import_rise_longsword_fx import read_dump

EPV = "vfx/provider/epv_pl/epv_l-swd/epvs-prg_0004_l-swd_00_0000.pfb.17"
REGISTRY = Path(os.environ["REASY_SOURCE"]) / "resources/data/dumps/rszmhrise.json"

def source(dump, temp, *, common_program=(), weapon_program=(), weapon_shell=()):
    weapon_mot = EPV.replace("epvs-prg","epvs-mot")
    common = "vfx/provider/epv_pl/epv_pl-cm/epvs-mot_0004_pl-cm_00_0000.pfb.17"
    specifications = {EPV: (0, {*range(10,501),3001,3005,3010,9000,9001,*weapon_program}),
                      weapon_mot: (10000,{100,200,201,4000,6000}),
                      common.replace("epvs-mot","epvs-prg"): (30000,{4600,*common_program}),
                      common: (20000,{0,10,11,20,50})}
    if weapon_shell:
        specifications[EPV.replace("epvs-prg", "epvs")] = (25000, set(weapon_shell))
    elements = []
    for path,raw in read_dump(dump,specifications).items():
        epv = temp / Path(path).name
        epv.write_bytes(raw)
        data = query(SimpleNamespace(source=epv, registry=REGISTRY, limit=1000,
                                     klass=None, type_id=None, instance=None, field=None, strings=None))
        objects = {o["instance"]: {k:v["value"] for k,v in o["fields"].items()} for o in data["instances"]}
        base,ids = specifications[path]
        for o in objects.values():
            if o.get("ID") not in ids:
                continue
            group = [objects[g]["GroupNameLv0"] for g in o["GroupNameParameters"] if objects[g]["Enable"]]
            if path==common:
                # Use the authored soil group on GU's native floor.
                group = [(group[0]+"&&&" if group else "")+"01_soil"]
            provider=dict(o,ID=o["ID"]+base)
            if path==EPV and o["ID"] in (2000,2001,2002):
                color=[objects[ref]["Color"] for ref in o["ExternParameters"]
                       if objects[ref]["Name"]=="Color" and objects[ref]["Type"]==1]
                if color:
                    provider["ExternColor"],=color
            elements.append((provider,group))
    paths = {o["v0"][0]+".2818730" for o,_ in elements}
    docs = {p:document_data(read_efx(raw,p)) for p,raw in read_dump(dump,paths).items()}
    sources, bindings = {}, []
    for e,group in elements:
        path = e["v0"][0]+".2818730"
        doc = docs[path]
        if doc["groups"] and group:
            indices = next(g["indices"] for g in doc["groups"] if g["name"] == group[0])
        else:
            indices = range(1, len(doc["entries"]))
        for i in indices:
            fields = {v["type"]: v["fields"] for v in doc["entries"][i]["attributes"]}
            if any(t in fields for t in ("TypeNoDraw","TypeNodeBillboard","TypePolygon")):
                continue
            # Field ribbons have world-space topology and follow the terrain.
            # Their sibling sprites still run through the native GU particles.
            if e["ID"] in (3001,3010) and fields.get("TypeMesh",{}).get("MeshPath","").endswith(("1301.mesh","1107.mesh")):
                continue
            sources[path, i] = fields
            bindings.append((e, (path, i)))
    return sources, bindings

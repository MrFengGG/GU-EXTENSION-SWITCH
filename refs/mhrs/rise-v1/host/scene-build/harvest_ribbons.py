"""Unwrap the two Sunbreak Harvest Moon meshes into circular GU terrain strips."""
import struct

import numpy as np
from import_rise_iai_fx import document_data, read_efx
from import_rise_longsword_fx import read_dump, texture

FIELD_EFX = "vfx/editor/efd_pl/efd_l-swd/efd_0004_l-swd_00_0070.efx.2818730"


def sample(pixels, coords):
    h, w = pixels.shape[:2]
    coords = coords % 1
    return pixels[(coords[..., 1] * h).astype(int), (coords[..., 0] * w).astype(int)] / 255.


def unwrap(mesh, diffuse, detail, tint):
    lod, = struct.unpack_from("<Q", mesh, 24)
    head, = struct.unpack_from("<Q", mesh, lod + 64)
    group, = struct.unpack_from("<Q", mesh, head + 16)
    count, = struct.unpack_from("<I", mesh, group + 8)
    _, ni, i0, v0 = struct.unpack_from("<4I", mesh, group + 16)
    if i0 or v0 or mesh[group + 1] != 1:
        raise ValueError("Unsupported Harvest Moon mesh layout")
    buffers, = struct.unpack_from("<Q", mesh, 80)
    layout, vertices, faces, _, _, n = struct.unpack_from("<QQQIIH", mesh, buffers)
    offsets = {t: start for t, _, start in
               (struct.unpack_from("<HHI", mesh, layout + 8*i) for i in range(n))}
    def stream(kind, dtype, width):
        return np.frombuffer(mesh, dtype, count*width, vertices + offsets[kind]).reshape(-1, width)
    xyz = stream(0, "<f4", 3)
    uv, uv2 = (stream(k, "<f2", 2).astype(float) for k in (2, 3))
    alpha = stream(5, "u1", 4)[:, 3] / 255.
    r = np.hypot(xyz[:, 0], xyz[:, 2])
    w, h = 512, 32
    points = np.column_stack(((np.arctan2(xyz[:, 0], xyz[:, 2])/(2*np.pi)) % 1,
                              (r-r.min())/np.ptp(r)))
    mask = np.zeros((h, w))
    for ids in np.frombuffer(mesh, "<u2", ni, faces).reshape(-1, 3):
        tri = points[ids].copy()
        if np.ptp(tri[:, 0]) > .5:
            tri[tri[:, 0] < .5, 0] += 1
        tri *= (w, h)
        a, b, c = tri
        basis = np.column_stack((b-a, c-a))
        if abs(np.linalg.det(basis)) < 1e-6:
            continue
        x, y = np.floor(tri.min(0)).astype(int)
        right, bottom = np.ceil(tri.max(0)).astype(int)
        yy, xx = np.mgrid[max(0,y):min(h,bottom), x:right]
        rates = (np.stack((xx+.5, yy+.5), axis=-1)-a) @ np.linalg.inv(basis).T
        weights = np.stack((1-rates.sum(-1), rates[..., 0], rates[..., 1]), axis=-1)
        base = sample(diffuse, weights @ uv[ids])
        noise = sample(detail, weights @ uv2[ids])
        # The outer material sweeps a sub-texel point texture around the
        # mesh. Integrate that footprint across U for the GU terrain strip.
        if diffuse.shape[0] * 8 < diffuse.shape[1]:
            profile = diffuse.max(axis=1) / 255.
            radial = np.clip(((yy+.5)/h*len(profile)).astype(int),0,len(profile)-1)
            base = profile[radial]
        value = base[..., 0]*base[..., 3]*(weights @ alpha[ids])*(.5+.5*noise[..., 0])
        keep = weights.min(-1) >= -1e-6
        np.maximum.at(mask, (yy[keep], xx[keep] % w), value[keep])
    alpha8 = np.rint(mask.reshape(8,4,128,4).mean(axis=(1,3))*255).astype("u1")
    if alpha8.max() < 3 or np.ptp(alpha8) == 0:
        raise ValueError("Harvest Moon material rasterized empty")
    rgba = np.empty((8,128,4), dtype="u1")
    rgba[..., :3] = tuple(tint >> shift & 255 for shift in (0,8,16))
    rgba[..., 3] = alpha8
    return rgba.tobytes()


def build(dump, decode, output):
    doc = document_data(read_efx(read_dump(dump,[FIELD_EFX])[FIELD_EFX], FIELD_EFX))
    for group, name in (("insideRing","inner"),("outsideRing","outer")):
        ids = next(g["indices"] for g in doc["groups"] if g["name"] == group)
        shape, = [a["fields"] for i in ids for a in doc["entries"][i]["attributes"] if a["type"]=="TypeMesh"]
        mesh = shape["MeshPath"].lower()+".2008058288"
        base, detail = [s.lower()+".28" for s in shape["texPaths"]]
        src = read_dump(dump, [mesh,base,detail])
        data = unwrap(src[mesh],texture(src[base],decode),texture(src[detail],decode),shape["Color"])
        output.mkdir(parents=True,exist_ok=True)
        (output/f"rise_harvest_{name}.rgba").write_bytes(data)
        if name == "inner":
            cast_path = FIELD_EFX.replace("0070.","0071.")
            cast = document_data(read_efx(read_dump(dump,[cast_path])[cast_path],cast_path))
            group = next(g for g in cast["groups"] if g["name"]=="発動時リング")
            field, = [a["fields"] for i in group["indices"] for a in cast["entries"][i]["attributes"]
                      if a["type"]=="TypeMesh" and a["fields"]["MeshPath"]==shape["MeshPath"]]
            if field["texPaths"] != shape["texPaths"]:
                raise ValueError("Cast ring uses another material")
            rgba = np.frombuffer(data,"u1").reshape(-1,4).copy()
            tint = field["Color"]
            rgba[:,:3] = [tint >> shift & 255 for shift in (0,8,16)]
            rgba[:,3] = np.rint(rgba[:,3]*((tint>>24)/255)).astype("u1")
            (output/"rise_harvest_cast.rgba").write_bytes(rgba.tobytes())


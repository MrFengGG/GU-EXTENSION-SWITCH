"""Read the local Switch PAKs and decode the scene texture mips."""
import ctypes
import io
import os
from pathlib import Path
import struct
import subprocess

import numpy as np
from PIL import Image
from mhrs_pak import Pak

ROOT = Path(__file__).resolve().parent
MASK32 = 0xFFFF_FFFF

MTU = "vfx/mtu/"
FLASH = MTU + "tex_0004_cm_04_0001_alpg.tex.28"
TRAIL = MTU + "tex_0004_cm_10_0091_alba.tex.28"
DIVIDING = MTU + "tex_0004_cm_10_0093_alba.tex.28"
TRAIL_MESH = MTU + "mesh_0004_cm_10_1010.mesh.2008058288"
DIVIDING_MESH = MTU + "mesh_0004_cm_10_1020.mesh.2008058288"

def hash_path(path):
    data = path.encode("utf-16le")
    value = MASK32
    for offset in range(0, len(data), 4):
        block = data[offset:offset + 4]
        word = (int.from_bytes(block, "little") * 0xCC9E2D51) & MASK32
        word = (word << 15 | word >> 17) & MASK32
        value ^= (word * 0x1B873593) & MASK32
        if len(block) == 4:
            value = ((value << 13 | value >> 19) * 5 + 0xE6546B64) & MASK32
    value ^= len(data)
    value = ((value ^ (value >> 16)) * 0x85EBCA6B) & MASK32
    value = ((value ^ (value >> 13)) * 0xC2B2AE35) & MASK32
    return value ^ (value >> 16)


def read_dump(dump, paths):
    names = {f"natives/nsw/{path}": path for path in paths}
    keys = {(hash_path(name.lower()), hash_path(name.upper())): path
            for name, path in names.items()}
    result = {}
    for file in sorted(dump.glob("re_chunk_000.pak*"), reverse=True):
        pak = Pak(file)
        try:
            for entry in pak.entries:
                key = entry["hashes"][1:3]
                if key not in keys:
                    continue
                path = keys.pop(key)
                if entry["flags"] == 0:
                    pak.f.seek(entry["off"])
                    data = pak.f.read(entry["csize"])
                else:
                    data = pak.data(entry["idx"])
                if len(data) != entry["usize"]:
                    raise ValueError(f"Incomplete Rise resource {path}")
                result[path] = data
                print(f"{file.name} #{entry['idx']} {path}")
        finally:
            pak.f.close()
        if not keys:
            return result
    raise FileNotFoundError(f"References missing from {dump}\n" + "\n".join(keys.values()))


def astc_decoder(work):
    # Reuse the local Recomp CPU decoder. The temporary DLL contains only its code.
    source = Path(os.environ["RECOMP_SOURCE"]) / "runtime/nvn/astc.c"
    library = work / "astc.dll"
    if not library.is_file():
        subprocess.run([os.environ.get("CC", "gcc"), "-O2", "-std=c11", "-shared", str(source), "-o", str(library)], check=True)
    decode = ctypes.CDLL(str(library.resolve())).astc_decode_ldr
    decode.argtypes = [
        ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32,
        ctypes.c_uint32, ctypes.c_uint32, ctypes.c_bool, ctypes.c_void_p,
    ]
    decode.restype = None
    return decode


def read_texture(data, decode):
    magic, version, width, height, depth, counts, fmt, layout = struct.unpack_from(
        "<4sI4HII", data
    )
    if magic != b"TEX\0" or version != 28 or depth != 1 or counts & 0xFFF != 1 or layout != 1:
        raise ValueError("Expected a 2D Switch texture")
    footprints = ((4, 4), (5, 4), (5, 5), (6, 5), (6, 6), (8, 5), (8, 6),
                  (8, 8), (10, 5), (10, 6), (10, 8), (10, 10), (12, 10), (12, 12))
    fmt_group, colorspace = divmod(fmt - 0x402, 3)
    if fmt in (0x48, 0x50, 0x62):
        bw, bh = 4, 4
        block_bytes = 16 if fmt == 0x62 else 8
    elif 0 <= fmt_group < len(footprints) and colorspace in (0, 1):
        bw, bh = footprints[fmt_group]
        block_bytes = 16
    else:
        raise ValueError(f"Unsupported em131 Switch pixel format {fmt:#x}")
    super_width = 1 << data[33]
    super_height = 1 << (data[32] & 15)
    offset, size, _ = struct.unpack_from("<QII", data, 40)
    raw = np.frombuffer(data[offset:offset + size], np.uint8)
    blocks_x, blocks_y = (width + bw - 1) // bw, (height + bh - 1) // bh
    y, x = np.indices((blocks_y, blocks_x))
    # Each GOB holds 4 x 8 packets of 16 bytes. GOBs run vertically in a super block.
    blocks_per_packet = 16 // block_bytes
    packets, sub = np.divmod(x, blocks_per_packet)
    stride = 4 * super_width
    columns = (blocks_x + stride * blocks_per_packet - 1) // (stride * blocks_per_packet)
    region = y // (8 * super_height) * columns + packets // stride
    gob = (
        region * super_width * super_height
        + (packets // 4 % super_width) * super_height + y // 8 % super_height
    )
    within = ((packets & 2) << 3) | ((packets & 1) << 1) | ((y & 6) << 1) | (y & 1)
    addresses = (gob * 32 + within) * 16 + sub * block_bytes
    if addresses.max() + block_bytes > len(raw):
        raise ValueError("em131 texture blocks outside the mip")
    blocks = raw[addresses[..., None] + np.arange(block_bytes)].tobytes()
    if fmt in (0x48, 0x50, 0x62):
        return read_bc_texture(blocks, width, height, fmt)
    rgba = np.empty((height, width, 4), dtype=np.uint8)
    decode(blocks, width, height, bw, bh, colorspace == 1, rgba.ctypes.data)
    return Image.fromarray(rgba)


def texture(data, decode):
    offset, stored, padded = struct.unpack_from("<QII", data, 40)
    # NSW strips the zero tail in the swizzled surface of these small mips.
    if not 0 < stored <= padded or offset + stored > len(data):
        raise ValueError("Invalid Switch effect mip")
    mip = bytearray(data[:offset + stored]) + bytes(padded - stored)
    struct.pack_into("<I", mip, 48, padded)
    return np.asarray(read_texture(mip, decode))

def read_bc_texture(blocks, width, height, fmt):
    # Pillow's DDS decoder accepts the same BC blocks with a DX10 pixel header.
    header = struct.pack("<7I11I", 124, 0x81007, height, width, len(blocks), 0, 1, *(0,) * 11)
    pixel = struct.pack("<II4s5I", 32, 4, b"DX10", *(0,) * 5)
    caps = struct.pack("<5I", 0x1000, 0, 0, 0, 0)
    dx10 = struct.pack("<5I", 0x47 if fmt == 0x48 else fmt, 3, 0, 1, 0)
    with Image.open(io.BytesIO(b"DDS " + header + pixel + caps + dx10 + blocks)) as image:
        return image.convert("RGBA")


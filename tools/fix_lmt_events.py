"""Patch MHGU LMT v67 motion blocks inside ARC v17 archives for real Switch hardware safety.

Fixes two real-hardware crash classes in custom LMT v67 blocks:
1. NULL (+0x34 == 0) event table pointer:
   cMotionList::setMotion (main+0x954640) unconditionally dereferences block+0x34.
   We append a 16-byte aligned standard 0x140-byte empty 4-group event table.
2. Shared/duplicate (+0x34 != 0) event table pointer across multiple slots (e.g. slots 40 & 42):
   MT Framework's LMT loader relocates ev_grp[0..3].ptr in-place for every slot.
   When two slots share the same +0x34 offset, ev_grp[g].ptr is relocated TWICE
   (2*base + off), causing an instant data abort when the second slot's events are read.
   We clone the 0x120-byte header and all 4 groups' event arrays to a unique 16-byte
   aligned copy for each duplicate reference.
"""
import os
import struct
import sys
import zlib


def patch_lmt_v67(raw: bytes) -> tuple[bytes, int, int]:
    if len(raw) < 8 or raw[:4] != b"LMT\x00":
        return raw, 0, 0
    ver, cnt = struct.unpack_from("<HH", raw, 4)
    if ver != 67:
        return raw, 0, 0

    ptrs = struct.unpack_from(f"<{cnt}I", raw, 8)
    null_slots = []
    dup_slots = []
    seen_p34 = set()

    for s, off in enumerate(ptrs):
        if off and off + 0x40 <= len(raw):
            p34 = struct.unpack_from("<I", raw, off + 0x34)[0]
            if p34 == 0:
                null_slots.append((s, off))
            elif p34 in seen_p34:
                dup_slots.append((s, off, p34))
            else:
                seen_p34.add(p34)

    if not null_slots and not dup_slots:
        return raw, 0, 0

    out = bytearray(raw)

    def align16():
        rem = len(out) & 15
        if rem:
            out.extend(b"\x00" * (16 - rem))

    # 1. Append empty 0x140-byte event table for every NULL +0x34 slot
    for s, off in null_slots:
        align16()
        fcnt = struct.unpack_from("<I", out, off + 8)[0]
        base = len(out)
        ev = bytearray(0x140)
        for g in range(4):
            struct.pack_into("<II", ev, g * 0x48 + 0x40, 1, base + 0x120 + g * 8)
            struct.pack_into("<II", ev, 0x120 + g * 8, 0, fcnt)
        out.extend(ev)
        struct.pack_into("<I", out, off + 0x34, base)

    # 2. Clone shared +0x34 event table (0x120-byte header + 4 group entry arrays)
    for s, off, src_p34 in dup_slots:
        align16()
        new_base = len(out)
        hdr = bytearray(raw[src_p34 : src_p34 + 0x120])
        arrays = bytearray()
        for g in range(4):
            g_cnt, g_ptr = struct.unpack_from("<II", raw, src_p34 + g * 0x48 + 0x40)
            if g_cnt > 0 and g_ptr > 0:
                # 16-byte align each group's entry array (matching native layout)
                rem = len(arrays) & 15
                if rem:
                    arrays.extend(b"\x00" * (16 - rem))
                new_g_ptr = new_base + 0x120 + len(arrays)
                arrays.extend(raw[g_ptr : g_ptr + g_cnt * 8])
                struct.pack_into("<II", hdr, g * 0x48 + 0x40, g_cnt, new_g_ptr)
        out.extend(hdr)
        out.extend(arrays)
        struct.pack_into("<I", out, off + 0x34, new_base)

    return bytes(out), len(null_slots), len(dup_slots)


def audit_lmt_v67(raw: bytes) -> tuple[int, int, list[str]]:
    if len(raw) < 8 or raw[:4] != b"LMT\x00":
        return 0, 0, []
    ver, cnt = struct.unpack_from("<HH", raw, 4)
    ptrs = struct.unpack_from(f"<{cnt}I", raw, 8)
    null34 = 0
    dup34 = 0
    seen_p34 = set()
    issues = []
    for s, off in enumerate(ptrs):
        if off == 0:
            continue
        if off + 0x40 > len(raw):
            issues.append(f"slot {s}: block OOB @0x{off:X}")
            continue
        tptr, tcnt, fcnt, loop = struct.unpack_from("<4I", raw, off)
        p34 = struct.unpack_from("<I", raw, off + 0x34)[0]
        if p34 == 0:
            null34 += 1
        else:
            if p34 in seen_p34:
                dup34 += 1
            seen_p34.add(p34)
            if p34 + 0x120 > len(raw):
                issues.append(f"slot {s}: p34 OOB @0x{p34:X}")
            else:
                for g in range(4):
                    g_cnt, g_ptr = struct.unpack_from("<II", raw, p34 + g * 0x48 + 0x40)
                    if g_cnt > 0 and (g_ptr == 0 or g_ptr + g_cnt * 8 > len(raw)):
                        issues.append(f"slot {s}: ev_grp[{g}] OOB 0x{g_ptr:X}*{g_cnt}")
        if tptr == 0 or tptr + tcnt * 0x24 > len(raw):
            issues.append(f"slot {s}: tracks OOB 0x{tptr:X}*{tcnt}")
    return null34, dup34, issues


def patch_arc(src_path: str, dst_path: str) -> tuple[int, int, int]:
    data = open(src_path, "rb").read()
    if len(data) < 12 or data[:4] != b"ARC\x00":
        raise ValueError(f"Not an ARC file: {src_path}")
    magic, ver, count, unk = struct.unpack_from("<4sHHI", data, 0)
    if ver != 17:
        raise ValueError(f"Unsupported ARC version {ver}: {src_path}")

    entries = []
    pos = 12
    total_lmts = 0
    total_null = 0
    total_dup = 0

    for _ in range(count):
        name_raw = data[pos : pos + 64]
        type_hash, comp_size, uncomp_flags, offset = struct.unpack_from("<IIII", data, pos + 64)
        pos += 80
        comp_bytes = data[offset : offset + comp_size]
        raw = zlib.decompress(comp_bytes)
        if raw[:4] == b"LMT\x00":
            new_raw, n_null, n_dup = patch_lmt_v67(raw)
            if n_null > 0 or n_dup > 0:
                total_lmts += 1
                total_null += n_null
                total_dup += n_dup
                comp_bytes = zlib.compress(new_raw, 9)
                uncomp_flags = (uncomp_flags & 0xE0000000) | len(new_raw)
        entries.append((name_raw, type_hash, comp_bytes, uncomp_flags))

    header_size = 12 + count * 80
    data_start = (header_size + 15) & ~15
    dir_buf = bytearray(struct.pack("<4sHHI", magic, ver, count, unk))
    body_buf = bytearray()
    cur_off = data_start

    for name_raw, type_hash, comp_bytes, uncomp_flags in entries:
        pad = (16 - (cur_off & 15)) & 15
        if pad:
            body_buf.extend(b"\x00" * pad)
            cur_off += pad
        dir_buf.extend(name_raw)
        dir_buf.extend(struct.pack("<IIII", type_hash, len(comp_bytes), uncomp_flags, cur_off))
        body_buf.extend(comp_bytes)
        cur_off += len(comp_bytes)

    if len(dir_buf) < data_start:
        dir_buf.extend(b"\x00" * (data_start - len(dir_buf)))

    out_bytes = bytes(dir_buf) + bytes(body_buf)

    m2, v2, c2, _ = struct.unpack_from("<4sHHI", out_bytes, 0)
    assert m2 == b"ARC\x00" and v2 == 17 and c2 == count
    p2 = 12
    for i in range(c2):
        th, cs, ufl, off = struct.unpack_from("<IIII", out_bytes, p2 + 64)
        p2 += 80
        raw2 = zlib.decompress(out_bytes[off : off + cs])
        assert len(raw2) == (ufl & 0x1FFFFFFF), f"size mismatch on entry {i}"
        if raw2[:4] == b"LMT\x00":
            n34, d34, iss = audit_lmt_v67(raw2)
            assert n34 == 0 and d34 == 0 and not iss, f"audit failed on entry {i}: null34={n34} dup34={d34} issues={iss}"

    os.makedirs(os.path.dirname(os.path.abspath(dst_path)), exist_ok=True)
    with open(dst_path, "wb") as f:
        f.write(out_bytes)
    return total_lmts, total_null, total_dup


if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("Usage: fix_lmt_events.py <src_dir> <dst_dir>")
        sys.exit(1)
    src_root, dst_root = sys.argv[1], sys.argv[2]
    patched_files = 0
    for dirpath, _, filenames in os.walk(src_root):
        for fn in sorted(filenames):
            if not fn.lower().endswith(".arc"):
                continue
            sp = os.path.join(dirpath, fn)
            rel = os.path.relpath(sp, src_root)
            dp = os.path.join(dst_root, rel)
            lmts, n_null, n_dup = patch_arc(sp, dp)
            if n_null > 0 or n_dup > 0:
                patched_files += 1
                print(
                    f"PATCHED {rel}: {lmts} LMT(s), null34={n_null}, dup34={n_dup} "
                    f"({os.path.getsize(sp)} -> {os.path.getsize(dp)} bytes)"
                )
            else:
                if os.path.abspath(sp) != os.path.abspath(dp) and os.path.exists(dp):
                    os.remove(dp)
    print(f"DONE: {patched_files} ARC file(s) patched and verified.")

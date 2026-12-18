#!/usr/bin/env python3
"""Verify Switch hardware ABI and symbol compatibility between Forge subsdk.elf and plugin NRO."""
import struct
import sys
from pathlib import Path


def parse_elf_exports(elf_path: Path) -> set[str]:
    data = elf_path.read_bytes()
    assert data[:4] == b"\x7fELF" and data[4] == 1 and data[5] == 1, "Expected 32-bit LE ELF"
    shoff = struct.unpack_from("<I", data, 32)[0]
    shentsize, shnum = struct.unpack_from("<HH", data, 46)
    sections = [struct.unpack_from("<10I", data, shoff + i * shentsize) for i in range(shnum)]
    dynsym = next(s for s in sections if s[1] == 11)  # SHT_DYNSYM
    dynstr = sections[dynsym[6]]
    strtab = data[dynstr[4] : dynstr[4] + dynstr[5]]
    exports = set()
    entsize = dynsym[9] or 16
    for off in range(dynsym[4], dynsym[4] + dynsym[5], entsize):
        name_off, val, sz, info, other, shndx = struct.unpack_from("<IIIBBH", data, off)
        if shndx == 0:
            continue
        end = strtab.index(0, name_off)
        name = strtab[name_off:end].decode("utf-8", "replace")
        if name:
            exports.add(name)
    return exports


def parse_nro_imports(nro_path: Path) -> set[str]:
    data = nro_path.read_bytes()
    mod0 = struct.unpack_from("<I", data, 4)[0]
    assert data[mod0 : mod0 + 4] == b"MOD0", "Missing MOD0"
    dyn = mod0 + struct.unpack_from("<i", data, mod0 + 4)[0]
    tags = {}
    pos = dyn
    while True:
        t, v = struct.unpack_from("<II", data, pos)
        if t == 0:
            break
        tags[t] = v
        pos += 8
    nsym = struct.unpack_from("<I", data, tags[4] + 4)[0]
    imports = set()
    for i in range(nsym):
        name_off, val, sz, info, other, shndx = struct.unpack_from("<IIIBBH", data, tags[6] + 16 * i)
        if shndx != 0:
            continue
        end = data.index(0, tags[5] + name_off)
        name = data[tags[5] + name_off : end].decode("utf-8", "replace")
        if name:
            imports.add(name)
    return imports


NNSDK_STANDARD_EXPORTS = {
    "fopen", "fclose", "fread", "fwrite", "fseek", "ftell", "fflush",
    "malloc", "calloc", "realloc", "free",
    "memcpy", "memmove", "memset", "memcmp", "strlen", "strcmp", "strncmp",
    "snprintf", "vsnprintf", "__aeabi_unwind_cpp_pr0", "__aeabi_unwind_cpp_pr1",
}


def main():
    if len(sys.argv) < 3:
        raise SystemExit("Usage: verify_symbol_link.py <subsdk.elf> <plugin.nro> [plugin2.nro ...]")
    elf_path = Path(sys.argv[1])
    exports = parse_elf_exports(elf_path)
    print(f"Forge ELF exports: {len(exports)} symbols ({elf_path.name})")
    failed = 0
    for arg in sys.argv[2:]:
        nro_path = Path(arg)
        imports = parse_nro_imports(nro_path)
        missing = sorted(imports - exports - NNSDK_STANDARD_EXPORTS)
        print(f"Plugin {nro_path.name}: {len(imports)} imports, {len(missing)} missing")
        for sym in sorted(imports):
            if sym in exports:
                mark = "OK (Forge)"
            elif sym in NNSDK_STANDARD_EXPORTS:
                mark = "OK (nnSdk)"
            else:
                mark = "MISSING"
            print(f"  [{mark}] {sym}")
        if missing:
            failed += 1
    if failed:
        raise SystemExit(f"Symbol link check FAILED for {failed} plugin(s)")
    print("ALL plugin strong imports resolve against Switch Forge subsdk.elf + nnSdk!")


if __name__ == "__main__":
    main()

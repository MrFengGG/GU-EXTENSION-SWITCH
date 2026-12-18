#!/usr/bin/env python3
"""Parse Switch Atmosphere crash_report + forge-loader.log and map PC/LR to local symbols."""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
ADDR2LINE = ROOT / "toolchains/devkitpro/devkitARM/bin/arm-none-eabi-addr2line.exe"
FORGE_ELF = ROOT / "forge/subsdk.elf"
WORLD_ELF = ROOT / "repo/01_plugins/mhw_ls_rebuild/target/armv7a-none-eabi/release/libmhw_ls_rebuild.so"
WILDS_ELF = ROOT / "refs/wilds/integration/target/armv7a-none-eabi/release/libmhw_ls_rebuild.so"


def addr2line(elf: Path, offset: int) -> str:
    if not ADDR2LINE.exists() or not elf.exists():
        return "(no local ELF/addr2line)"
    out = subprocess.check_output(
        [str(ADDR2LINE), "-f", "-C", "-e", str(elf), f"0x{offset:x}"],
        text=True, stderr=subprocess.DEVNULL,
    ).strip().splitlines()
    return " @ ".join(out) if out else "(unknown)"


def main():
    if len(sys.argv) < 2:
        raise SystemExit("Usage: python decode_crash.py <atmosphere_crash_report.log> [forge-loader.log]")
    report = Path(sys.argv[1]).read_text(encoding="utf-8", errors="replace")
    print("=== Atmosphere Crash Summary ===")
    for pat in [r"Program ID:.*", r"Process Name:.*", r"Description:.*", r"Fault Address:.*", r"PC:.*", r"LR:.*"]:
        for m in re.findall(pat, report):
            print(" ", m.strip())

    # Parse module table (Module Name + Start - End)
    modules = []
    for m in re.finditer(r"^\s*([A-Za-z0-9_.\-]+)\s+([0-9a-fA-F]+)\s*-\s*([0-9a-fA-F]+)", report, re.M):
        modules.append((m.group(1), int(m.group(2), 16), int(m.group(3), 16)))

    # Parse LoadModule base from optional forge-loader.log
    nro_base = None
    if len(sys.argv) >= 3:
        flog = Path(sys.argv[2]).read_text(encoding="utf-8", errors="replace")
        m = re.search(r"LoadModule begin:.*image=0x([0-9a-fA-F]+)", flog)
        if m:
            nro_base = int(m.group(1), 16)
            print(f"\nForge log NRO image base: 0x{nro_base:08x}")

    print("\n=== PC / LR / Stack Symbol Lookup ===")
    addrs = []
    for label in ("PC", "LR"):
        m = re.search(rf"\b{label}:\s*([0-9a-fA-F]+)", report)
        if m:
            addrs.append((label, int(m.group(1), 16)))
    for m in re.finditer(r"ReturnAddress\[\d+\]:\s*([0-9a-fA-F]+)", report):
        addrs.append(("BT", int(m.group(1), 16)))

    for label, addr in addrs:
        hit = None
        for name, lo, hi in modules:
            if lo <= addr < hi:
                hit = (name, addr - lo)
                break
        if hit:
            name, off = hit
            extra = ""
            if "subsdk9" in name.lower() or "mhguforge" in name.lower():
                extra = " -> " + addr2line(FORGE_ELF, off)
            print(f"  {label}: 0x{addr:08x} ({name}+0x{off:x}){extra}")
        elif nro_base and addr >= nro_base and addr - nro_base < 0x02000000:
            off = addr - nro_base
            print(f"  {label}: 0x{addr:08x} (NRO+0x{off:x})")
            print(f"       World ELF: {addr2line(WORLD_ELF, off)}")
            print(f"       Wilds ELF: {addr2line(WILDS_ELF, off)}")
        else:
            print(f"  {label}: 0x{addr:08x} (outside listed modules)")


if __name__ == "__main__":
    main()

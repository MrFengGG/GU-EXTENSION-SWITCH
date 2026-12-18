"""Restore generated build tables from the matching release's compiled mod."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
PLUGIN = "romfs/nativeNX/plugins/mhw_ls_rebuild.nro"


def restore_headers(target, plugin, headers):
    for filename, tables in headers.items():
        lines = ["/* Generated from this release's compiled attachment tables. */"]
        if filename == "attachment_data.h":
            lines.append("typedef struct {unsigned slot,frames,offset;} MLAttachmentClip;")
        for declaration, offset, count, fields, encoding in tables:
            unpack = struct.Struct(f"<{fields}{encoding}")
            scalar = "[" not in declaration
            lines.append(f"static const {declaration}={{")
            for index in range(count):
                values = unpack.unpack_from(plugin, offset + index * unpack.size)
                if encoding == "f":
                    tokens = [f"{value:.9e}f" for value in values]
                else:
                    tokens = [str(value) for value in values]
                if declaration.startswith("float rise_sheathe330_pose"):
                    lines.append("{{" + ",".join(tokens[:7]) + "},{" + ",".join(tokens[7:]) + "}},")
                elif fields == 1 or scalar:
                    lines.append(",".join(tokens) + ",")
                else:
                    lines.append("{" + ",".join(tokens) + "},")
            lines.append("};")
        (target / filename).write_text("\n".join(lines) + "\n", encoding="ascii")


def restore_icons(target, plugin, icons):
    lines = [f"const SPRITE_SIZE: f32 = {icons['sprite_size']:.1f};"]
    unpack = struct.Struct("<BBBBI")
    for name in ("red", "blue"):
        offset, count = icons[name]
        lines.append(f"const {name.upper()}: &[(u8, u8, u8, u8, u32)] = &[")
        for index in range(count):
            left, top, right, bottom, color = unpack.unpack_from(plugin, offset + index * unpack.size)
            lines.append(f"    ({left},{top},{right},{bottom},0x{color:08x}),")
        lines.append("];")
    (target / "rise_scroll_icons.rs").write_text("\n".join(lines) + "\n", encoding="ascii")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("release_zip", type=Path)
    args = cli.parse_args()
    layout = json.loads((ROOT / "tools/build_inputs.json").read_text(encoding="utf-8"))
    with ZipFile(args.release_zip) as archive:
        info = archive.getinfo(PLUGIN)
        if info.file_size != layout["plugin_size"]:
            cli.error("Use the matching v1.4.32-Recomp standalone package.")
        plugin = archive.read(info)
    if hashlib.sha256(plugin).hexdigest() != layout["plugin_sha256"]:
        cli.error("Use the matching v1.4.32-Recomp standalone package.")

    cache = ROOT / ".cache"
    attachments = cache / "mhw_ls_animation_port"
    attachments.mkdir(parents=True, exist_ok=True)
    restore_headers(attachments, plugin, layout["headers"])
    restore_icons(cache, plugin, layout["icons"])
    print(f"Restored build inputs in {cache}")


if __name__ == "__main__":
    main()

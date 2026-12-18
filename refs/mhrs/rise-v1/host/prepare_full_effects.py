"""Assemble a private full-effects test directory from the V1.0 standard ZIP."""
import argparse
from pathlib import Path, PurePosixPath
import shutil
from zipfile import ZipFile


NRO = "romfs/nativeNX/plugins/mhw_ls_rebuild.nro"
FX = "romfs/nativeNX/arc/forge/rise_ls_fx.arc"


def prepare(standard, build_inputs, scene, out):
    files = Path(__file__).with_name("scene-files.txt").read_text(encoding="utf-8").splitlines()
    missing = [name for name in files if not (scene / name).is_file()]
    if missing:
        raise FileNotFoundError(f"Missing generated scene files: {', '.join(missing)}")
    mod = out / "mods/rise_iai"
    with ZipFile(standard) as base, ZipFile(build_inputs) as extra:
        members = [item for item in base.namelist() if item.startswith("romfs/nativeNX/") and not item.endswith("/")]
        required = {NRO, "romfs/nativeNX/arc/forge/rise_longsword.arc"}
        if not required <= set(members):
            raise ValueError("Select a V1.0 standard ZIP")
        for name in [*members, FX]:
            parts = PurePosixPath(name).parts
            if ".." in parts or chr(92) in name or ":" in name:
                raise ValueError(f"Invalid mod member: {name}")
        mod.mkdir(parents=True, exist_ok=False)
        for name in members:
            if name not in (NRO, FX):
                base.extract(name, mod)
        for name in (NRO, FX):
            extra.extract(name, mod)
    art = out / "iai_scene"
    art.mkdir()
    for name in files:
        shutil.copyfile(scene / name, art / name)
    print(f"Prepared {out}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("standard_zip", type=Path)
    parser.add_argument("build_inputs_zip", type=Path)
    parser.add_argument("scene", type=Path)
    parser.add_argument("output", type=Path)
    cfg = parser.parse_args()
    prepare(cfg.standard_zip, cfg.build_inputs_zip, cfg.scene, cfg.output)

"""Stage the Long Sword effect sample against the official Android 0.21.7 source."""
import argparse
from pathlib import Path
import shutil
from zipfile import ZipFile

from apply_recomp_0217 import insert, stage_host

APP_ID = "io.github.morerokk.mhgurecomp.iai.local"
UPSTREAM_ID = "io.github.morerokk.mhgurecomp"
ABI = "arm64-v8a"


def write_asset_manifest(source, target):
    files = sorted(p.relative_to(source).as_posix() for p in source.rglob("*") if p.is_file())
    directories = {Path(p).parent.as_posix() for p in files}
    for path in tuple(directories):
        directories.update(p.as_posix() for p in Path(path).parents if p != Path("."))
    lines = ["/* Generated from the paired revision 9 payload. */",
             '    setenv("MHGU_IAI_SCENE", "1", 0);',
             '    setenv("MHGU_IAI_EXTENDED", "1", 0);']
    for directory in sorted(directories, key=lambda p: (p.count("/"), p)):
        lines.append(f'    mkdir(android_path("{directory}"), 0777);')
    for filename in files:
        lines.append(f'    unpack("{filename}", true);')
    target.write_text("\n".join(lines) + "\n", encoding="utf8")


def stage_android(host, prepared, official_apk):
    stage_host(host)
    payload = host / "android/iai-assets"
    shutil.copytree(prepared / "iai_scene", payload / "iai_scene", dirs_exist_ok=True)
    shutil.copytree(prepared / "mods/rise_iai/romfs", payload / "mods/iai_f40/romfs", dirs_exist_ok=True)

    write_asset_manifest(payload, host / "runtime/platform/iai_android_assets.inc")

    insert(host / "runtime/platform/android.c",
           '    unpack("pipelines.list", true);',
           '#include "iai_android_assets.inc"\n    unpack("pipelines.list", true);')
    insert(host / "android/apk.mk", "APK_DEPS     = android/AndroidManifest.xml",
           "APK_DEPS     = $(shell find android/iai-assets -type f) android/AndroidManifest.xml")
    insert(host / "android/apk.mk",
           '"$(BUILD_TOOLS)/aapt2" compile --dir android/res -o $(APK_O)/res.zip',
           'cp -R android/iai-assets/. $(APK_O)/assets/\n'
           '"$(BUILD_TOOLS)/aapt2" compile --dir android/res -o $(APK_O)/res.zip')

    # Keep the Java class names and JNI symbols from upstream, and give this
    # install its own Android application/data identity.
    manifest = host / "android/AndroidManifest.xml"
    insert(manifest, f'package="{UPSTREAM_ID}"', f'package="{APP_ID}"')
    insert(manifest, f'android:authorities="{UPSTREAM_ID}.logs"',
           f'android:authorities="{APP_ID}.logs"')
    insert(host / "runtime/main.c", f'Android/data/{UPSTREAM_ID}/files/data',
           f'Android/data/{APP_ID}/files/data')
    text = manifest.read_text(encoding="utf8")
    for old_label in ("MHGU Recomp","MHGU Recomp IAI F40"):
        text=text.replace(f'android:label="{old_label}"','android:label="MHGU Recomp 崛起太刀"')
    manifest.write_text(text,encoding="utf8")
    insert(host / "android/res/xml/shortcuts.xml",
           f'android:targetPackage="{UPSTREAM_ID}"', f'android:targetPackage="{APP_ID}"')
    java = host / "android/java/io/github/morerokk/mhgurecomp"
    insert(java / "LogProvider.java", f'"{UPSTREAM_ID}.logs"', f'"{APP_ID}.logs"')
    insert(java / "LogActivity.java", f'"{UPSTREAM_ID}.CRASH"', f'"{APP_ID}.CRASH"')

    lib = host / "build-android/lib" / ABI
    lib.mkdir(parents=True, exist_ok=True)
    with ZipFile(official_apk) as apk, apk.open(f"lib/{ABI}/libmhgugame.so") as src:
        with (lib / "libmhgugame.so").open("wb") as dst:
            shutil.copyfileobj(src, dst)
    print(f"Staged {APP_ID} in {host}")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("host", type=Path)
    cli.add_argument("prepared", type=Path)
    cli.add_argument("official_apk", type=Path)
    args = cli.parse_args()
    stage_android(args.host.resolve(), args.prepared.resolve(), args.official_apk.resolve())

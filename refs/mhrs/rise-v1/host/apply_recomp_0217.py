"""Apply the full-effects host hooks to upstream Recomp 0.21.7."""
import argparse
from pathlib import Path
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
TAG = "2a411a9106dae4c86c4e04c998d969fb92da009b"


def insert(file, old, new):
    text = file.read_text(encoding="utf8")
    if new in text:
        return
    if text.count(old) != 1:
        raise ValueError(f"Unexpected source at {file}: {old!r}")
    file.write_text(text.replace(old,new),encoding="utf8")

def stage_host(host):
    if subprocess.check_output(["git","-C",host,"rev-parse","HEAD"],text=True).strip()!=TAG:
        raise ValueError("Expected official Recomp 0.21.7")
    runtime = host/"runtime"
    vk = runtime/"nvn/vulkan"
    shutil.copyfile(HERE/"iai_bridge.inc",runtime/"iai_bridge.inc")
    shutil.copyfile(HERE/"iai_snapshot.h",runtime/"iai_snapshot.h")
    shutil.copyfile(HERE/"harvest_perimeter_keys.h",runtime/"harvest_perimeter_keys.h")
    shutil.copyfile(HERE/"iai_pass.inc",vk/"iai_pass.inc")
    insert(runtime/"forge.c",'HLE_FUNC("forge_log", f_log)', '#include "iai_bridge.inc"\nHLE_FUNC("forge_log", f_log)')
    insert(vk/"exec.c","void vk_end_pass(void) {",'#include "iai_pass.inc"\nvoid vk_end_pass(void) {')
    insert(vk/"exec.c","    ui_group_end();\n    if (ui_nrecent", "    iai_draw();\n    ui_group_end();\n    if (ui_nrecent")
    insert(vk/"exec.c","    VkFramebuffer fb = vk_framebuffer(pass_rp, views, nviews, minw, minh);",
           "    VkFramebuffer fb = vk_framebuffer(pass_rp, views, nviews, minw, minh);\n"
           "    iai_scene_fb = fb;\n    iai_scene_color = pass_ncolor == 1 && nviews ? att[0] : NULL;")
    insert(runtime/"hle/camera_jitter.c","if (!g_config.fsr && !g_test) return;",
           'if (!g_config.fsr && !g_test && !getenv("MHGU_IAI_SCENE")) return;')


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path)
    stage_host(parser.parse_args().checkout.resolve())

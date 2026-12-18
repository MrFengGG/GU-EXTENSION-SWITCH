# 从普通版自建全特效 / Build full effects from the standard mod

原 V1.0 通用包与既有全特效构建输入须配套使用。通用双语普通版使用更新后的插件和圆月声库。

The original universal V1.0 ZIP and existing full-effects build inputs are a matched set. The universal bilingual ZIP uses the updated plugin and Harvest Moon banks.

[Windows 中文](full-effects-windows.md#中文) · [Android 中文](full-effects-android.md#中文) · [Windows in English](full-effects-windows.md#english) · [Android in English](full-effects-android.md#english)

## 中文

全特效版本按 Windows 和 Android 分别构建。下方既有构建输入对应原通用包。

普通版提供招式、动作、装备、音效、HUD、震动及 GU 引擎内效果。全特效版沿用这些内容，再由定制 Recomp 渲染多层刀光、场景折射及遮挡。

| 普通版缺少什么 | 从哪里生成或取得 |
| --- | --- |
| 全特效 NRO 与配对的 `rise_ls_fx.arc` | [V1.0 构建组件](https://github.com/Akumi-xu/MHRS-Style-Long-Sword-for-MHGU-Recomp/releases/download/v1.0.0-Recomp/MHRS-Style-Long-Sword-v1.0.0-Recomp-FullEffects-BuildInputs.zip)提供这两个 MOD 文件。组装脚本覆盖普通版 NRO、添加原生特效 ARC，沿用普通版的动作与声库。 |
| `iai_scene/` 的网格、纹理、时间轴与着色器 | [场景生成器](../rise-v1/host/scene-build/build_assets.py)读取本机 Switch《曙光》本体及补丁 PAK。它通过 REasy 读取 EPV、EFX 和 UVS，从 mesh/TEX 生成 `.meshbin`、RGBA 图集及 `.timeline`。仓库的 GLSL 在运行时由 shaderc 编译。 |
| 定制宿主 | 从 Recomp 0.21.7 源码接入 Forge 场景桥接、相机记录和 Vulkan pass。Windows 生成 EXE，Android 生成 ARM64 APK。两平台均使用玩家自己的 MHGU 1.4.0 数据。 |

### 生成两平台共用场景

在本仓库根目录用 Windows PowerShell 运行。使用 Python 3.13、NumPy、Pillow、zstandard、mmh3 与 MSYS2 UCRT64 GCC。REasy 按固定提交的说明配置解析器和本机模块。将示例路径替换为实际路径。曙光输入目录要直接包含原名 `re_chunk_000.pak` 及对应补丁 PAK。转换在电脑上完成，Android 用户也执行此步骤。

```powershell
git clone --branch 0.21.7 https://github.com/morerokk/MHGURecomp.git D:/build/recomp-0217
git clone https://github.com/yun-wulian/REasy.git D:/build/REasy
git -C D:/build/REasy checkout 8c35b7c39e47b26f27b9ef46e13fdd330c9ddbba
$env:RECOMP_SOURCE = 'D:/build/recomp-0217'
$env:REASY_SOURCE = 'D:/build/REasy'
$env:PYTHONPATH = $env:REASY_SOURCE
$env:Path = "C:/msys64/ucrt64/bin;$env:Path"
python rise-v1/host/scene-build/build_assets.py D:/build/generated-scene --dump D:/dumps/Sunbreak/romfs
```

生成器另写出 `spirit_frames.h` 与 `harvest_perimeter_keys.h`。最终进入 `iai_scene/` 的文件见 [清单](../rise-v1/host/scene-files.txt)。原始 PAK 和生成输出留在本机。随后按平台指南组装。

### 从源码重编全特效插件

有 [普通版 NRO 本地构建输入](../rise-v1/BUILD.md)时，执行 `git apply --directory=rise-v1 rise-v1/host/full-guest.patch`。用 `python rise-v1/host/scene-build/iai_motion_camera_keys.py D:/build/camera --dump D:/dumps/Sunbreak/romfs` 生成 MOT155 相机表。将 `iai_camera_keys.h` 与两个生成的场景头文件复制至 `rise-v1/plugin/c/`，沿用普通版 Forge 构建命令生成 NRO，覆盖组装后的本地 NRO。原生特效 ARC 随配套组件提供 GU 侧特效资源与 ID。

### 其他分支

先用该分支加载普通版。然后移植 Forge 桥接及快照结构，接入 `forge_iai_scene_sample_v18`。创建 Vulkan 场景 framebuffer 时记录颜色附件，在光照后、HUD 前调用 `iai_draw()`，FSR 关闭时仍记录相机。折射会切换 render pass，需按目标分支复核颜色、深度、布局、同步、MSAA 和 HDR。Relink 与其他分支需要各自构建与实测。

## English

Full-effects builds are platform-specific. These existing build inputs match the original universal package.

The standard mod supplies the moveset, motion and weapon files, audio, HUD, rumble and GU-native effects. Full effects add host-rendered layered trails, refraction and depth occlusion.

| Missing from the standard ZIP | How to obtain it |
| --- | --- |
| Full-effects NRO and paired `rise_ls_fx.arc` | The [V1.0 build inputs](https://github.com/Akumi-xu/MHRS-Style-Long-Sword-for-MHGU-Recomp/releases/download/v1.0.0-Recomp/MHRS-Style-Long-Sword-v1.0.0-Recomp-FullEffects-BuildInputs.zip) supply these two mod files. Assembly replaces the standard NRO and adds the ARC, retaining the standard moves and audio. |
| `iai_scene/` meshes, textures, timelines and shaders | The [scene generator](../rise-v1/host/scene-build/build_assets.py) uses REasy to read EPV, EFX and UVS from your Switch Sunbreak base and patch PAKs. It converts mesh/TEX to `.meshbin`, RGBA atlases and `.timeline` files, and copies the GLSL shaders for runtime shaderc compilation. |
| Custom host | Patch Recomp 0.21.7 with the Forge scene bridge, camera capture and Vulkan pass. Build a Windows EXE or an ARM64 APK. Both use your own MHGU 1.4.0 data. |

### Generate the shared scene

Run the PowerShell commands above from this repository on a Windows build computer for either target. Use Python 3.13, NumPy, Pillow, zstandard, mmh3 and MSYS2 UCRT64 GCC. Prepare the parser and native modules according to the pinned REasy checkout. Point `--dump` to the folder directly containing `re_chunk_000.pak` and its matching patch PAKs under their original names. Keep the input PAKs and generated files local. The generator also emits `spirit_frames.h` and `harvest_perimeter_keys.h`. See the [runtime asset list](../rise-v1/host/scene-files.txt), then continue to the platform guide.

### Rebuild the full-effects plugin from source

With the [standard plugin's local build inputs](../rise-v1/BUILD.md), run `git apply --directory=rise-v1 rise-v1/host/full-guest.patch`. Generate the MOT155 header with `python rise-v1/host/scene-build/iai_motion_camera_keys.py D:/build/camera --dump D:/dumps/Sunbreak/romfs`. Copy `iai_camera_keys.h` and the two scene headers into `rise-v1/plugin/c/`. Use the standard Forge build command, then replace the NRO in the assembled test directory. Use the paired native effects ARC for the GU-side effects and resource IDs.

### Other branches

Verify the standard mod first. Port the Forge bridge and snapshot layout for `forge_iai_scene_sample_v18`. Capture the scene color attachment at framebuffer creation, call `iai_draw()` after lighting and before HUD, and keep camera capture active with FSR off. Refraction switches render passes. Check color, depth, image layouts, synchronization, MSAA and HDR on the target branch. Relink and other forks require branch-specific builds and playtests.

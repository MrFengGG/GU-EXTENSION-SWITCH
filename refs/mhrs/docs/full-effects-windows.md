# Windows · 从普通版自建全特效 / Build full effects from the standard ZIP

请用原 V1.0 通用包搭配本指南的构建组件。通用双语普通包里的插件和圆月声库属于新版。

Use the original V1.0 universal ZIP with the build inputs in this guide. The universal bilingual ZIP uses the updated plugin and Harvest Moon banks.

## 中文

准备 V1.0 通用普通版 ZIP、配对的全特效构建组件、自己的 MHGU 1.4.0 数据和 [本地生成的场景](full-effects.md#生成两平台共用场景)。普通版给出完整招式与声音。构建组件提供全特效 NRO 和原生特效 ARC。生成器补齐 `iai_scene/`，下面的步骤会生成宿主 EXE 和配套 DLL。

1. 在本仓库根目录的 PowerShell 中运行以下命令。两个 ZIP 均从同一 V1.0 Release 下载，替换示例路径。输出目录须是新的。

   ```powershell
   python rise-v1/host/prepare_full_effects.py D:/download/MHRS-Style-Long-Sword-v1.0.0-Recomp-Universal-Standard.zip D:/download/MHRS-Style-Long-Sword-v1.0.0-Recomp-FullEffects-BuildInputs.zip D:/build/generated-scene D:/build/prepared-win
   python rise-v1/host/apply_recomp_0217.py D:/build/recomp-0217
   ```

2. 在 MSYS2 UCRT64 环境按上游文档准备宿主依赖和 Python 工具。从 Recomp checkout 构建。示例的 MHGU 目录下应有合并到 1.4.0 的 `exefs/` 与 `romfs/`。输出在 `build/`。[Recomp 0.21.7 Windows 构建](https://github.com/morerokk/MHGURecomp/blob/0.21.7/README.md#building-from-source)

   ```sh
   cd /d/build/recomp-0217
   make gen GAME=/d/dumps/MHGU
   make -j8 GAME=/d/dumps/MHGU
   ```

3. 将 `prepared-win/iai_scene/` 放入 `build/`，将 `prepared-win/mods/rise_iai/` 放入 `build/mods/`。从 `build/` 启动编好的 EXE。测试前在 `mhgurecomp.ini` 的 `[Application]` 内把 `SaveLocation` 设为副本存档所在目录，并确认没同时启用普通太刀包。

   ```powershell
   Set-Location D:/build/recomp-0217/build
   $env:MHGU_IAI_SCENE = '1'
   $env:MHGU_IAI_EXTENDED = '1'
   $env:MHGU_HOME = (Get-Location).Path
   .\mhgurecomp.exe
   ```

4. 在 `log.txt` 确认 Forge 加载 `mods/rise_iai/` 的 NRO。进任务实按大小居合、神威、樱花与圆月。先用 SDR、关闭 MSAA 验证场景遮挡与折射，再测试所用的图形设置。

## English

Start with the V1.0 universal standard ZIP, its matching build inputs, your own MHGU 1.4.0 data, and the [locally generated scene](full-effects.md#generate-the-shared-scene). The standard ZIP provides the moveset and audio. The build inputs supply the full-effects NRO and native effects ARC. The scene generator creates `iai_scene/`. The Windows build below produces the host EXE and matching DLL.

1. From this repository, run the first PowerShell block above with your downloaded V1.0 ZIP paths and a new output folder.
2. Prepare the upstream dependencies for MSYS2 UCRT64, then run the two `make` targets shown above with your own merged MHGU 1.4.0 `exefs/` and `romfs/`. The output is in `build/`. [Recomp 0.21.7 Windows build documentation](https://github.com/morerokk/MHGURecomp/blob/0.21.7/README.md#building-from-source)
3. Copy `prepared-win/iai_scene/` into `build/` and `prepared-win/mods/rise_iai/` into `build/mods/`. Point `SaveLocation` under `[Application]` in the test copy's `mhgurecomp.ini` to a copied save, enable only the full-effects mod, and launch with the last PowerShell block above.
4. Check `log.txt` for the Forge NRO under `mods/rise_iai/`. Playtest both Iai slashes, Sacred Sheathe, Sakura Slash and Harvest Moon in a hunt. Verify occlusion and refraction with SDR and MSAA off, then test your intended graphics settings.

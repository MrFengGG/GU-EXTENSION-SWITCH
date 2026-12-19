# MHGU Switch 大气层（Atmosphère）多风格太刀实机适配与整合项目

> **免责声明与开源致谢**  
> 本项目仅做 **Nintendo Switch 实机大气层（Atmosphère）适配、稳定性修复、内存优化与独立风格整合**，全部太刀招式与核心机制归功于下方列出的原作者与上游开源项目。**切勿用于任何商业/倒卖用途，请免费获取与分享。**

## 参考项目与致谢（References & Credits）

| 项目 | 作者 / 仓库 | 在本项目中的用途 |
| --- | --- | --- |
| **Forge (Switch 实机加载器前置)** | [Fexty12573/forge](https://github.com/Fexty12573/forge)（PR #7 `bbc540f` by **Lawrence-al**） | 提供 Switch 实机 `subsdk9` 插件加载、只读页安全写入（`forge_mem_write`）、NVN ImGui 叠层与实机权限 `main.npdm`；本项目在此基础上补充了导出符号、独立「荒野风格」与键位切换、32 位 NVN/ImGui 内存防溢出加固与进程内崩溃捕获。 |
| **MHGU 世界风格太刀 v1.3** | [CDD0321/MHGU-WORLD-STYLE-LONG-SWORD](https://github.com/CDD0321/MHGU-WORLD-STYLE-LONG-SWORD)（作者：**幼刀CDD & GPT** · [B 站演示](https://www.bilibili.com/video/BV1mTC2zKE12/)） | 提供世界风格太刀核心动作、源码、资产与道具箱独立「世界风格」设计参考。 |
| **MHGU 崛起+曙光风格太刀 v1.32.0** | [Akumi-xu/MHRS-Style-Long-Sword-for-MHGU-Recomp](https://github.com/Akumi-xu/MHRS-Style-Long-Sword-for-MHGU-Recomp)（作者：**Akumi-xu** · [GameBanana](https://gamebanana.com/mods/753541) · [B 站演示](https://www.bilibili.com/video/BV11zCBzGEN6/)） | 提供崛起+曙光风格太刀动作、替换技菜单与预合并 ARC 资产。 |
| **荒野太刀 · 凌越扩展 v0.353-FX311** | [zeta233/MHGU-Wilds-Long-Sword](https://github.com/zeta233/MHGU-Wilds-Long-Sword)（作者：**zeta233**） | 提供《怪物猎人 荒野》太刀动作移植（v0.353-FX311）与 Switch/Recomp 源码及资产。 |
| **MHGURecomp 生态** | [morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp) | 上游太刀 MOD 面向的 Recomp 插件规范与运行生态参考。 |

---

> **给新会话的 Antigravity / 开发者快速接手说明**  
> 本项目运行于 **美/欧版《怪物猎人 GU》v1.4.0（Title ID: `0100770008dd8000`，官方自带简繁中文）**，目标是在 **Nintendo Switch 实机大气层（Atmosphère）** 环境下稳定运行并持续优化三套高完成度太刀 MOD（**世界 v1.3 NoImGui / 崛起+曙光 v1.32.0 / 荒野 v0.353-FX311 独立风格版**），后续视实机稳定情况演进到游戏内多风格整合与自定义功能扩展。  
> **不适用于日版 MHXX（`0100C3800049C000`）**，因主程序 `main` NSO 函数与虚表偏移完全不同。

---

## 1. 当前进度与已完成交付（路线 A 已完成）

我们已经打通了完整的 **本地交叉编译 → 实机重定位与符号校验 → Switch 打包 → 崩溃反查** 闭环：

1. **统一 Switch 实机 MHGU Forge 加载器（`forge/`，作为本仓库内置子项目）**：
   - 基于 `Fexty12573/forge` PR #7（`bbc540f`，Lawrence-al 的 Switch 实机启动与 NRO 加载修复），已完整整合为本仓库 `forge/` 子项目（含已应用补丁的 `forge/libs/*` 依赖源码，克隆即可直接浏览与构建；`imgui_draw.cpp` 几何上限保护补丁亦归档于 `forge/patches/cimgui-imgui-draw-budget.patch`）。
   - 已解决原版 Forge 主线在 Switch 实机崩溃的全部根因，补齐跨三套 MOD 的缺失导出符号，并新增：
     - **荒野 FX311 独立第 7 风格（「荒野风格」）** 与道具箱 `X` 键切换荒野/GU 按键布局（`forge/source/forge/wilds_style.cpp`，含收刀 `ZR` 拔刀气刃斩）；
     - **Switch 32 位 NVN/ImGui 内存防溢出加固**（关闭 Wilds 的 `AntiAliasedFill`、紧凑 NVN transient pool、移除非致命 OOM 的 `std::terminate()`、所有 `ImDrawList` 写入函数两级几何预算保护）；
     - **进程内崩溃与异常捕获日志**（`forge/source/forge/log_file.cpp`，兼容大气层金手指，不改 `system_settings.ini`）。
   - 默认日志级别设为 `info`（`forge/data/config.ini`），上机自动在 TF 卡根目录写 `sd:/forge-loader.log`。
2. **三套太刀 MOD 全部完成 Switch 实机适配与校验**：
   - **世界风格太刀 v1.3**（`repo/`，分支 `switch-atmosphere`，HEAD: `be7233c`）：从源码本地编译出 **完整版（Full）** 与 **无 ImGui 兜底版（NoImGui）**。
   - **崛起+曙光太刀 v1.32.0**（`refs/mhrs/` + `refs/extracted_mhrs/`）：采用完整版 23 个预合并 ARC + Release NRO，已验证通过实机重定位校验与全部 43 个符号解析（含 `RiseSpiritGauge.tex` 4MB 贴图支持）。
   - **荒野太刀 v0.353**（`refs/wilds/` + `refs/extracted_wilds/`）：从源码本地编译出 **Switch 轻量标准版（`Lite`，仅 1.27 MB）** 与 **无叠层安全兜底版（`NoOverlay`，仅 1.21 MB / 9 个纯 Forge 导入）**，同时保留原版 `v0.353-FX311`（55 MB 内存占用，备选）。
3. **打包产物（`dist/`）**：
   - `dist/MHGU_All3Styles_SimpleModManager_Switch.zip`（201 MB）：内含 6 个自包含子模组（`mods/MHGU/<ModName>/contents/0100770008dd8000/...`），在 Switch SimpleModManager 中单选切换。
   - 5 个独立大气层直拷包（`atmosphere/contents/0100770008dd8000/...`）。
   - `dist/Switch实机调试排错指南.txt` + 根目录自动崩溃反查脚本 `decode_crash.py`。

---

## 2. 目录结构与 Git 分支清单

> **注意**：整个项目路径必须保持纯 **ASCII**（中文路径会导致 `arm-none-eabi-gcc` / `cargo-forge` / `make` 异常）。

```text
mhgu-world-ls/
├── README.md                          # 本交接文档
├── build_switch_atmosphere.ps1        # 一键重编 Forge + 世界太刀 NRO（Full/NoImGui）+ 校验 + 打包
├── package_all_route_a.ps1            # 一键把三套太刀打包为 SimpleModManager 大合集 + 5 个独立大气层包
├── verify_symbol_link.py              # 静态检查 NRO 全部强导入符号能否在 forge/subsdk.elf + nnSdk 解析
├── decode_crash.py                    # 解析大气层 crash_report + forge-loader.log 并用 addr2line 定位源码行号
│
├── forge/                             # Switch 实机 Forge 加载器子项目（含独立荒野风格、内存加固与崩溃捕获）
│   ├── subsdk.elf / subsdk.nso        # 带 -g 调试符号的 ELF（供 addr2line 反查）与 NSO（部署为 exefs/subsdk9）
│   ├── main.npdm                      # 由 metadata/main-hardware.npdm 校验生成的实机权限 NPDM
│   ├── data/                          # config.ini (level=info), fonts/Roboto-Medium.ttf, shaders/compiled/imgui.fbin
│   ├── tools/check_relocations.py     # ELF/NSO 实机重定位检查器
│   └── libs/                          # 5 个 git submodule (cimgui, iniparser, libnx, nnheaders, switch-tools)
│
├── repo/                              # 世界太刀 v1.3 源码 (分支: switch-atmosphere, HEAD: be7233c)
│   ├── .cache/mhw_ls_animation_port/attachment_data.h  # 由 prepare.py 从原版 ZIP 恢复的本地编译头文件
│   ├── 01_plugins/mhw_ls_rebuild/     # Rust + C 插件源码（产物 target/.../libmhw_ls_rebuild.so 含调试信息）
│   └── tools/check_relocations.py     # NRO 实机重定位检查器
│
├── refs/                              # 崛起+曙光 与 荒野 上游仓库及资源
│   ├── mhrs/                          # Akumi-xu/MHRS-Style-Long-Sword-for-MHGU-Recomp (v1.32.0)
│   ├── extracted_mhrs/                # 解压后的 MHRS v1.32.0-Recomp-Full（23 个预合并 ARC + NRO）
│   ├── wilds/                         # zeta233/MHGU-Wilds-Long-Sword (v0.353，含 motion-headers/attachment_data.h)
│   ├── extracted_wilds/               # 解压后的 Wilds v0.353-FX311 Switch 包（含全部 Switch ARC 资产）
│   └── downloads/                     # 原始上游压缩包缓存
│
├── extracted/                         # 解压后的 MHGU_WORLD_STYLE_v1.3_Recomp.zip（提供世界太刀 ARC 资产）
├── MHGU_WORLD_STYLE_v1.3_Recomp.zip   # 世界太刀 v1.3 原始发布包（prepare.py 依赖）
│
├── toolchains/                        # 自包含便携工具链（跨电脑可直接整目录拷贝！）
│   ├── devkitpro/                     # devkitARM GCC 16.1.0 + binutils 2.46 + newlib + rules + crtls + general-tools
│   ├── bin/make.exe                   # GNU Make 4.4.1 (MSYS2)
│   ├── mingw64/                       # MinGW64 binutils (提供 dlltool.exe 给 Windows GNU Rust)
│   └── downloads/                     # 安装包缓存（可删以减小拷贝体积）
│
└── dist/                              # 全部编译成品与最终大气层 / SMM 压缩包
    ├── mhw_ls_rebuild_full.nro
    ├── mhw_ls_rebuild_no_imgui.nro
    ├── wilds_builds/
    │   ├── wilds_v0353_switch_lite.nro
    │   └── wilds_v0353_switch_no_overlay.nro
    ├── MHGU_All3Styles_SimpleModManager_Switch.zip
    ├── MHGU_WORLD_STYLE_v1.3_Switch_Atmosphere.zip
    ├── MHGU_WORLD_STYLE_v1.3_Switch_Atmosphere_NoImGui.zip
    ├── MHGU_RISE_SUNBREAK_v1.32_Switch_Atmosphere.zip
    ├── MHGU_WILDS_v0.353_Lite_Switch_Atmosphere.zip
    ├── MHGU_WILDS_v0.353_NoOverlay_Switch_Atmosphere.zip
    └── Switch实机调试排错指南.txt
```

---

## 3. 跨电脑迁移与环境搭建指南

### 方式 A：直接拷贝本项目目录到新电脑（最快，约 2 分钟恢复）
1. 整目录拷贝 `mhgu-world-ls/` 到新电脑的**纯 ASCII 路径**（可跳过 `toolchains/downloads/` 和 `refs/downloads/` 省空间，但**保留 `toolchains/devkitpro/`、`toolchains/bin/`、`toolchains/mingw64/`**）。
2. 确保新电脑安装了 **Git for Windows**（含 Git Bash）和 **Python 3.10+**。
3. 在新电脑安装 Rust 工具链与 `cargo-mhgu-forge 1.5.0`（国内环境推荐 `rsproxy.cn` 镜像，不依赖 MSVC）：
   ```powershell
   $env:RUSTUP_DIST_SERVER = 'https://rsproxy.cn'
   $env:RUSTUP_UPDATE_ROOT = 'https://rsproxy.cn/rustup'
   curl.exe -fSL -o rustup-init.exe 'https://rsproxy.cn/rustup/dist/x86_64-pc-windows-gnu/rustup-init.exe'
   .\rustup-init.exe -y --default-host x86_64-pc-windows-gnu --default-toolchain nightly-2026-10-24 --component rust-src --profile minimal
   ```
   并在 `%USERPROFILE%\.cargo\config.toml` 配置镜像（如需要）：
   ```toml
   [source.crates-io]
   replace-with = 'rsproxy-sparse'
   [source.rsproxy-sparse]
   registry = "sparse+https://rsproxy.cn/index/"
   ```
   然后安装 `cargo-mhgu-forge 1.5.0`（把本项目的 `toolchains\mingw64\bin` 临时加入 PATH 以提供 `dlltool.exe`）：
   ```powershell
   $env:PATH = "$env:USERPROFILE\.cargo\bin;<项目路径>\toolchains\mingw64\bin;$env:PATH"
   cargo +nightly-2026-10-24 install cargo-mhgu-forge --version 1.5.0 --locked
   ```
4. 运行 `.\build_switch_atmosphere.ps1` 验证环境畅通（脚本已自动探测 Git 安装路径，不再硬编码盘符）。

### 方式 B：如果在新电脑未拷贝 `toolchains/`，需重装 `devkitARM 16.1.0`
- **版本强约束**：`forge/` PR #7 的 `libs/libstdcxx-pic/` 与 **devkitARM GCC 16.1.0** 头文件严格绑定（见 `forge/docs/hardware-compatibility.md`）。
- 所需包（从 `https://pkg.devkitpro.org/packages/` 用 `User-Agent: pacman/6.1.0` 下载 `.pkg.tar.zst` 解压去掉 `opt/devkitpro/` 前缀，注意处理 tar hardlinks）：
  - `windows/x86_64/devkitarm-gcc-16.1.0-1-x86_64.pkg.tar.zst`
  - `windows/x86_64/devkitarm-binutils-2.46.0-1-x86_64.pkg.tar.zst`
  - `windows/x86_64/general-tools-1.4.4-1-x86_64.pkg.tar.zst`
  - `devkitarm-newlib-4.6.0.20260123-5-any.pkg.tar.zst`
  - `devkitarm-rules-1.6.0-4-any.pkg.tar.zst`
  - `devkitarm-crtls-1.2.6-1-any.pkg.tar.zst`
- GNU Make 4.4.1 从清华 MSYS2 镜像 `https://mirrors.tuna.tsinghua.edu.cn/msys2/msys/x86_64/` 提取 `usr/bin/make.exe` 放入 `toolchains/bin/`（复用 Git Bash 的 `msys-2.0.dll`）。

---

## 4. 核心技术背景与已踩过的坑（新会话必读！）

### 4.1 为什么原版 Forge / Recomp MOD 不能直接跑在 Switch 实机？
1. **官方 `Fexty12573/forge` 主线（v1.5.1 / v2.0.0）只面向 Ryujinx 模拟器，实机必崩**：
   - `hook.c` / `patch.c` 直接对只读 `.text` / `.rodata` 页写内存（实机 MMU 直接 Data Abort）；
   - `subsdk.nso` 存在写只读页重定位（TEXTREL）；
   - `main.npdm` 缺少 SVC `0x4B/0x4C/0x5F/0x74/0x75` 权限；
   - `nvn::CommandBuffer` 8 字节对齐与 13 个 SDK 数学函数 AAPCS-VFP 软/硬浮点 ABI 不匹配。
   - **已由 PR #7（`bbc540f`）修复**：通过 `forge_mem_write()`（`svcMapProcessMemory` 映射可写别名 + `svcFlushProcessDataCache` + unmap）写入只读代码/虚表页，并用 `metadata/main-hardware.npdm` 提供实机 SVC 权限（含 `svcOutputDebugString = 0x27`）。
2. **三套 MOD 与 Switch Forge 的符号对齐（我们已全部解决）**：
   - **符号 1**：`forge_graphics_isMenuOpen`（MHGURecomp 导出名） vs `forge_graphics_isMenuVisible`（Switch Forge 导出名）。
     - 修复：在 `forge/source/forge/graphics.cpp` 补上 `forge_graphics_isMenuOpen` 别名转发到 `forge_graphics_isMenuVisible`；同时在 `repo/01_plugins/mhw_ls_rebuild/c/world_control_layout.inc` 直接改为调用 `forge_graphics_isMenuVisible`。
   - **符号 2**：`forge_graphics_registerTexture` / `forge_graphics_unregisterTexture`（Forge v2.0.0 新增 API，荒野 `v0.353-FX311` 强导入）。
     - 修复：从 `forge` `origin/main` (v2.0.0) 反向移植至 `forge/source/forge/graphics.cpp` 与 `imgui_impl_nvn.cpp` 并写入 `exported.txt`。
   - **运行时必需资源**：Forge 启动图形层时必须能在 `romfs/nativeNX/forge/` 找到 `config.ini`、`fonts/Roboto-Medium.ttf` 和 `shaders/compiled/imgui.fbin`。
3. **验证铁律（每次改动编译后必须跑通这 3 道门禁）**：
   - `python forge/tools/check_relocations.py forge/subsdk.elf forge/subsdk.nso` → **PASS**
   - `python repo/tools/check_relocations.py <plugin.nro>` → **PASS**（检查无 DT_TEXTREL、无只读页重定位、无 `_Znw/_Zdl` C++ 分配器导入）
   - `python verify_symbol_link.py forge/subsdk.elf <plugin.nro>` → **0 missing**（识别 `subsdk.elf` 1560 个导出 + Switch `nnSdk` 标准 musl/unwind 符号）

### 4.2 三套太刀源码细节与已知坑点
| 模块 | 关键事实与已知坑点 |
| --- | --- |
| **世界太刀 v1.3 (`repo/`)** | - 完整可自编译（已通过 `prepare.py` 还原 `.cache/mhw_ls_animation_port/attachment_data.h`）。<br>- 道具箱独立第 7 行「世界风格」在 `world_style_menu.c`，存档标记藏在配装表保留字节 `world_style_save.c`。<br>- 派生状态机（`world_ground_graph.h` + `world_command_driver.inc`）编译自《世界：冰原》原版 FSM：必须先攻击再特纳、特纳/小居合/大居合后不可直接再特纳。<br>- 新增编译开关 `ML_SWITCH_NO_IMGUI=1`（见 `build.rs` / `src/lib.rs`），用于产出零 ImGui 导入兜底版。<br>- `w07.arc`（bank 5 上限 256 槽）已用到 slot 246（占 62 槽，余 <10 槽）。 |
| **崛起+曙光 v1.32.0 (`refs/mhrs/`)** | - Release 完整包带 23 个预合并 ARC 与通过重定位检查的 `mhw_ls_rebuild.nro`（43/43 符号解析通过）。<br>- 依赖 `ImTextureData_*` + `igRegisterUserTexture` 加载 4MB `RiseSpiritGauge.tex`，已确认 Switch Forge `imgui_impl_nvn.cpp` 完整支持 `ImGuiBackendFlags_RendererHasTextures` 与独立 NVN `MemoryPool` 分配。<br>- **源码坑点**：上游仓库未公开本地生成的私有头文件（`body_iai_keys.h`, `body_sacred_data.h`, `std_silk.h`, `aura_keys.h`, `veil_keys.h` 等，见 `refs/mhrs/rise-v1/BUILD.md`），暂不能直接从源码重编；如需修改其逻辑，需先从 Release NRO 逆向提取这些只读表。 |
| **荒野太刀 v0.353 (`refs/wilds/`)** | - `refs/wilds/integration/` 源码完整（含 `motion-headers/attachment_data.h`），可直接用 `refs/wilds/scripts/build.ps1 -Platform Switch` 本地重编！<br>- 上游 `v0.353-FX311` 预编 NRO 达 **21 MB + 34 MB BSS（~55 MB 内存）**，32 位 Switch 容易 OOM；本地编译的 `v0.353-Switch-Lite` 仅 **1.27 MB + 237 KB BSS（~1.5 MB）**，优先使用！<br>- 上游 README 提到 Switch 实机在进集中模式 / 空挥居合 / 见切时曾有闪退报告。源码已内置 3 个诊断开关：`ML_SWITCH_NO_OVERLAY=1`（已编出 `NoOverlay` 兜底版，仅 9 个导入）、`ML_SWITCH_NATIVE_FOCUS_POSE=1`、`ML_SWITCH_GUARD_DIAGNOSTICS=1`。<br>- **已知编译坑点**：当前 `refs/wilds/integration/c/world_adapter.inc` 中，若开启 `ML_SWITCH_NATIVE_FOCUS_POSE=1`，会把 `valor_sheathe` 与 `VALOR_SHEATHE_EVADE_SLOT` 错误包在 `#if !ML_SWITCH_NATIVE_FOCUS_POSE` 内导致编译失败。若实机需要开 `ML_SWITCH_GUARD_DIAGNOSTICS=1`（它依赖 `ML_SWITCH_NATIVE_FOCUS_POSE=1`），只需先把 `valor_sheathe` 相关定义移出该宏守卫即可编译。 |

### 4.3 Windows PowerShell 5.1 / Python 坑点
- 本项目使用 `pyenv-win` 时 `python` 是 `.bat` 包装脚本，**切勿向 `python -c` 传入含换行符的多行字符串**（`cmd.exe` 会截断报错）；请先用 `sys.executable` 拿到真实 `python.exe` 或写成独立 `.py` 文件。
- 在 Git Bash 中构建 `forge/` 时，必须把 `PYTHON` 设为真实 `python.exe` 的 POSIX 路径（`build_switch_atmosphere.ps1` 已自动处理）。

---

## 5. 常用构建与打包命令

在项目根目录的 PowerShell 中执行：

```powershell
# 1. 全量重编 Switch Forge 加载器 + 世界太刀（Full & NoImGui）+ 符号校验 + 打包世界版 ZIP
.\build_switch_atmosphere.ps1

# 2. 仅修改了世界太刀源码，跳过 Forge 重编（约 5 秒）
.\build_switch_atmosphere.ps1 -SkipForge

# 3. 仅修改了 Forge 加载器源码，跳过世界太刀重编
.\build_switch_atmosphere.ps1 -SkipPlugin

# 4. 重新编译荒野 v0.353 Switch 轻量标准版（修改 refs/wilds/integration 后）
$env:RUSTUP_TOOLCHAIN = "nightly-2026-10-24-x86_64-pc-windows-gnu"
$env:ARM_GCC = "$PWD\toolchains\devkitpro\devkitARM\bin\arm-none-eabi-gcc.exe"
$env:PATH = "$PWD\toolchains\devkitpro\devkitARM\bin;$env:USERPROFILE\.cargo\bin;$PWD\toolchains\mingw64\bin;$env:PATH"
$env:ML_PACKAGE_VERSION = "v0.353-Switch-Lite"
.\refs\wilds\scripts\build.ps1 -Platform Switch -OutputPath .\dist\wilds_builds\wilds_v0353_switch_lite.nro

# 5. 重新打包路线 A 全部 5 个独立大气层包 + SimpleModManager 三合一整合包
.\package_all_route_a.ps1

# 6. 校验任意 NRO 的实机重定位与符号完整性
python repo\tools\check_relocations.py <path\to\plugin.nro>
python verify_symbol_link.py forge\subsdk.elf <path\to\plugin.nro>
```

---

## 6. Switch 实机 Debug 与崩溃排查工作流（给新会话的排错 SOP）

当用户在 Switch 实机测试反馈黑屏、未生效、掉帧或崩溃（如大气层蓝屏 `2168-0002`）时，请按以下标准流程处理：

### 第 1 步：向用户索取 4 项现场信息
1. `sd:/forge-loader.log`（Forge 每次启动重写）
2. `sd:/atmosphere/crash_reports/` 下最新一份 `*_0100770008dd8000.log`（如有崩溃）
3. 当前在 SimpleModManager 启用的是哪一个包（如 `01_World_LS_v1.3_Full` / `03_Wilds_LS_v0.353_Lite`）
4. 触发崩溃或异常的具体操作（启动画面 / 进道具箱 / 进任务 / 按特定组合键如集中模式、居合、见切）

### 第 2 步：运行自动崩溃反查工具
```powershell
python decode_crash.py <crash_report.log> <forge-loader.log>
```
脚本会自动：
- 提取异常类型（Data Abort / Prefetch Abort / Undefined Instruction）、`Fault Address`、`PC`、`LR` 及调用栈 `ReturnAddress[]`；
- 判定地址落在 `main` / `subsdk9`（Forge） / 动态 NRO（根据 `forge-loader.log` 中的 `LoadModule begin: ... image=0x...` 计算相对偏移）；
- 调用 `toolchains/devkitpro/devkitARM/bin/arm-none-eabi-addr2line.exe` 对照本地保留的带符号 ELF：
  - `forge/subsdk.elf`
  - `repo/01_plugins/mhw_ls_rebuild/target/armv7a-none-eabi/release/libmhw_ls_rebuild.so`
  - `refs/wilds/integration/target/armv7a-none-eabi/release/libmhw_ls_rebuild.so`
  直接定位到具体 C/Rust 函数名与源码行号！

### 第 3 步：典型问题快速分诊表
| 现象 / 日志特征 | 根因判断 | 处理方向 |
| --- | --- | --- |
| TF 卡根目录没有 `forge-loader.log` | `exefs/subsdk9` 未生效 | 检查路径 `0100770008dd8000`、游戏版本是否为美/欧 1.4.0、LayeredFS 是否开启 |
| `LoadModule result: rc != 0` | NRO 加载失败（缺符号 / 重定位 / 内存不足） | 跑 `verify_symbol_link.py` + `check_relocations.py`；若为荒野 FX311 改用 `Lite` |
| `native guards rejected` / `foreign_vtable_refused` | 与其他插件/金手指 Hook 冲突或游戏非 1.4.0 | 关闭其他修改太刀/玩家伤害的插件与金手指 |
| `Full` / `Lite` 崩，但换 `NoImGui` / `NoOverlay` 不崩 | Switch NVN ImGui 前景叠层渲染、贴图或视口裁剪问题 | 排查 `forge/source/forge/graphics/imgui_impl_nvn.cpp` 或插件的 `#[forge::imgui_free_render]` |
| `NoImGui` / `NoOverlay` 依然在特定招式崩 | C/Rust 核心 Hook、空指针、对齐或堆栈溢出 | 用 `decode_crash.py` 定位 PC/LR；荒野可修好 `ML_SWITCH_GUARD_DIAGNOSTICS` 宏后出诊断包逐阶段刷盘定位 |
| `forge-loader.log` 信息不够细 | 默认 `level = info` | 让用户把 `romfs/nativeNX/forge/config.ini` 改为 `level = debug` 复现 |

---

## 7. 后续演进方向（供新会话参考）

1. **实机稳定化与优化（当前最优先）**：
   - 根据真机日志逐一验证并修通「世界 v1.3」「崛起曙光 v1.32」「荒野 v0.353」三套包在 Switch 掌机（720p）与底座（1080p）下的稳定性、帧率与 NVN ImGui 叠层表现。
   - 如荒野在实机复现集中模式/居合/见切闪退，优先修复 `refs/wilds/integration/c/world_adapter.inc` 的 `ML_SWITCH_NATIVE_FOCUS_POSE` 编译守卫以便产出 `SafeDiag` 诊断包精准定位。
2. **路线 B（未来可选：游戏内道具箱三合一）**：
   - 将道具箱拓展为多风格枚举（世界 / 崛起曙光 / 荒野），不破坏原生 6 风格；
   - 将三套动作从 `w07.arc`（256 槽上限）拆分为独立外挂 `.arc` 并按所选风格在进任务时**按需动态加载**（防 Switch 32 位进程 OOM）；
   - 如需源码级合并崛起 v1.32，需先编写提取脚本从崛起 Release NRO 还原缺失的私有只读数据头文件，或采用统一路由调度层隔离三套状态机。

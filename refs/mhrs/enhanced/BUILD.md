# 构建 / Build

需要 Windows、Python 3.10+、Rust nightly（2026-10-24 已验证）及 `rust-src`、`cargo-mhgu-forge` 1.5.0 和 ARM GNU Embedded 工具链（xPack 15.2.1-1.1 已验证）。将 ARM 工具链的 `bin` 加入 `PATH`，也可设置 `ARM_GCC` 指向编译器。使用 ASCII 路径。

Use Windows, Python 3.10+, Rust nightly (tested with 2026-10-24) with `rust-src`, `cargo-mhgu-forge` 1.5.0, and the ARM GNU Embedded toolchain (tested with xPack 15.2.1-1.1). Put its `bin` directory on `PATH`. You can also set `ARM_GCC` to the compiler path. Use an ASCII path.

从仓库的 `enhanced/` 目录运行以下命令。 / Run from this repository’s `enhanced/` directory.

```powershell
python tools/restore_build_inputs.py "C:\path\to\MHGU-World-Style-Long-Sword-Rise-Port-Enhanced_v1.4.32-Recomp.zip"
./build.ps1
```

第一个命令从[本版独立安装包](https://github.com/Akumi-xu/MHGU-World-Style-Long-Sword-Rise-Moveset-Port/releases/download/v1.4.32-Recomp/MHGU-World-Style-Long-Sword-Rise-Port-Enhanced_v1.4.32-Recomp.zip)的 NRO 还原构建所需的挂点表与切书图标数据，保存到本地 `.cache/`。第二个命令编译加强版并检查 NRO 重定位。产物为 `01_plugins/mhw_ls_rebuild/mhw_ls_rebuild.nro`，可放入已安装 MOD 的 `romfs/nativeNX/plugins/`。

The first command restores the attachment and scroll-icon build tables from the matching [standalone release](https://github.com/Akumi-xu/MHGU-World-Style-Long-Sword-Rise-Moveset-Port/releases/download/v1.4.32-Recomp/MHGU-World-Style-Long-Sword-Rise-Port-Enhanced_v1.4.32-Recomp.zip) into the local `.cache/`. The second builds the Enhanced plugin and checks NRO relocations. The output is `01_plugins/mhw_ls_rebuild/mhw_ls_rebuild.nro`. Place it in `romfs/nativeNX/plugins/` in the installed mod.

游戏内默认设置见 [defaults](defaults/gu_world_style_settings.ini)，文件供参考。狩技首次使用时从角色已有配置初始化。安装包与插件哈希见 [RELEASE.json](RELEASE.json)。

See [defaults](defaults/gu_world_style_settings.ini) for the in-game defaults. This file is a reference. Hunter Arts are initialized from the character’s existing loadout on first use. The archive and plugin hashes are in [RELEASE.json](RELEASE.json).

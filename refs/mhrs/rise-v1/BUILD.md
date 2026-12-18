# v1.32.0-Recomp 构建 / Build

普通版使用 plugin、shared 和 shared-items。host 与根目录旧工具仅供历史版本参考。使用 Rust nightly、rust-src、ARM GNU Embedded 和 cargo-mhgu-forge。在下方输入目录准备本地生成的装备、音效、动作和特效头文件及 ls_common，包括 body_iai_keys.h、body_sacred_data.h、std_silk.h, std_silk_hands.h、aura_keys.h、veil_keys.h 和圆月数据。游戏资源与生成输入不随源码分发，单独克隆无法生成完整安装包。配合本版 romfs 使用，无需改启动器。

The standard build uses plugin, shared and shared-items. The host and legacy root tools are historical. Install Rust nightly, rust-src, ARM GNU Embedded and cargo-mhgu-forge. Supply locally generated equipment, sound, animation and VFX headers, including the files listed above, Harvest Moon data and ls_common in the input directory. A clean checkout excludes game assets and generated inputs and cannot reproduce the whole ZIP by itself. Pair the NRO with this release’s romfs. No launcher modifications are needed.

```powershell
$env:RISE_LS_BUILD_INPUTS = 'D:/local/v1-build-inputs'
$env:ML_WORLD_COMBAT = '1'
$env:ML_WORLD_INPUT_VM = '1'
$env:ML_WORLD_PRESENTATION = '1'
$env:ML_WORLD_STYLE_ENHANCED = '1'
Set-Location plugin
cargo forge build --release
python ../check_relocations.py mhw_ls_rebuild.nro
```

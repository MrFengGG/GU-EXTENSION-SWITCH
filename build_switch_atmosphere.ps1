param(
    [switch]$SkipForge,
    [switch]$SkipPlugin,
    [switch]$CleanForge
)

$ErrorActionPreference = "Stop"

$Root = $PSScriptRoot
$Toolchains = Join-Path $Root "toolchains"
$DevkitPro = Join-Path $Toolchains "devkitpro"
$DevkitArmBin = Join-Path $DevkitPro "devkitARM\bin"
$MakeBin = Join-Path $Toolchains "bin"
$MingwBin = Join-Path $Toolchains "mingw64\bin"
$GitCmdPath = (Get-Command git -ErrorAction Stop).Source
$GitRoot = Split-Path (Split-Path $GitCmdPath -Parent) -Parent
$GitUsrBin = Join-Path $GitRoot "usr\bin"
$GitCmdDir = Join-Path $GitRoot "cmd"
$CargoBin = Join-Path $env:USERPROFILE ".cargo\bin"

$ForgeDir = Join-Path $Root "forge"
$RepoDir = Join-Path $Root "repo"
$PluginDir = Join-Path $RepoDir "01_plugins\mhw_ls_rebuild"
$OrigZip = Join-Path $Root "MHGU_WORLD_STYLE_v1.3_Recomp.zip"
$DistDir = Join-Path $Root "dist"
$TitleId = "0100770008dd8000"

# Configure toolchains strictly for this process
$env:DEVKITPRO = ($DevkitPro -replace '\\', '/')
$env:DEVKITARM = (($DevkitPro + "\devkitARM") -replace '\\', '/')
$env:RUSTUP_TOOLCHAIN = "nightly-2026-10-24-x86_64-pc-windows-gnu"
$env:ARM_GCC = Join-Path $DevkitArmBin "arm-none-eabi-gcc.exe"
$env:PYTHON = "python"
$env:PATH = "$MakeBin;$DevkitArmBin;$CargoBin;$MingwBin;$GitUsrBin;$env:PATH"

New-Item -ItemType Directory -Force -Path $DistDir | Out-Null

# 1. Build Switch hardware Forge loader (PR #7 + forge_graphics_isMenuOpen alias)
if (-not $SkipForge) {
    Write-Host "=== [1/4] Building Switch Hardware Forge Loader (subsdk.nso + main.npdm) ===" -ForegroundColor Cyan
    Push-Location $ForgeDir
    try {
        $bash = Join-Path $GitUsrBin "bash.exe"
        $pyExe = (python -c "import sys; print(sys.executable)").Trim()
        $pyUnix = '/' + $pyExe[0].ToString().ToLower() + ($pyExe.Substring(2) -replace '\\', '/')
        $dkpUnix = '/' + $DevkitPro[0].ToString().ToLower() + ($DevkitPro.Substring(2) -replace '\\', '/')
        $makeUnix = '/' + $MakeBin[0].ToString().ToLower() + ($MakeBin.Substring(2) -replace '\\', '/')
        $forgeUnix = '/' + $ForgeDir[0].ToString().ToLower() + ($ForgeDir.Substring(2) -replace '\\', '/')
        $gitCmdUnix = '/' + $GitCmdDir[0].ToString().ToLower() + ($GitCmdDir.Substring(2) -replace '\\', '/')
        if ($CleanForge) {
            & $bash -lc "set -euo pipefail; export DEVKITPRO='$dkpUnix'; export DEVKITARM='$dkpUnix/devkitARM'; export PATH='${makeUnix}:${dkpUnix}/devkitARM/bin:${gitCmdUnix}:/usr/bin:`$PATH'; cd '$forgeUnix'; make PYTHON='$pyUnix' clean"
        }
        & $bash -lc "set -euo pipefail; export DEVKITPRO='$dkpUnix'; export DEVKITARM='$dkpUnix/devkitARM'; export PATH='${makeUnix}:${dkpUnix}/devkitARM/bin:${gitCmdUnix}:/usr/bin:`$PATH'; cd '$forgeUnix'; make -j6 PYTHON='$pyUnix'"
        if ($LASTEXITCODE -ne 0) { throw "Forge build failed with exit code $LASTEXITCODE" }
        python tools/check_relocations.py subsdk.elf subsdk.nso
        if ($LASTEXITCODE -ne 0) { throw "Forge relocation check failed" }
    } finally {
        Pop-Location
    }
}

# 2. Build World Long Sword plugin NROs (Full + NoImGui fallback)
$FullNro = Join-Path $DistDir "mhw_ls_rebuild_full.nro"
$NoImguiNro = Join-Path $DistDir "mhw_ls_rebuild_no_imgui.nro"

if (-not $SkipPlugin) {
    Write-Host "=== [2/4] Preparing attachment headers & building World Long Sword NRO ===" -ForegroundColor Cyan
    if (-not (Test-Path (Join-Path $RepoDir ".cache\mhw_ls_animation_port\attachment_data.h"))) {
        Push-Location $RepoDir
        try {
            python prepare.py $OrigZip
            if ($LASTEXITCODE -ne 0) { throw "prepare.py failed" }
        } finally { Pop-Location }
    }

    Push-Location $PluginDir
    try {
        $env:ML_WORLD_COMBAT = "1"
        $env:ML_WORLD_INPUT_VM = "1"
        $env:ML_WORLD_PRESENTATION = "1"
        foreach ($name in @("ML_ANIMATION_PREVIEW","ML_ATTACHMENT_PREVIEW","ML_WORLD_AUDIO_PROBE","ML_WORLD_FX_PROBE")) {
            Remove-Item "Env:$name" -ErrorAction SilentlyContinue
        }

        Write-Host "--- Building Full version (with ImGui presentation effects) ---"
        $env:ML_SWITCH_NO_IMGUI = "0"
        cargo forge build --release
        if ($LASTEXITCODE -ne 0) { throw "Full plugin build failed" }
        Copy-Item -Force "mhw_ls_rebuild.nro" $FullNro
        python ..\..\tools\check_relocations.py $FullNro
        if ($LASTEXITCODE -ne 0) { throw "Full NRO relocation check failed" }
        python ..\..\tools\nro_info.py $FullNro

        Write-Host "--- Building No-ImGui fallback version (native particles & audio only) ---"
        $env:ML_SWITCH_NO_IMGUI = "1"
        cargo forge build --release
        if ($LASTEXITCODE -ne 0) { throw "NoImGui plugin build failed" }
        Copy-Item -Force "mhw_ls_rebuild.nro" $NoImguiNro
        python ..\..\tools\check_relocations.py $NoImguiNro
        if ($LASTEXITCODE -ne 0) { throw "NoImGui NRO relocation check failed" }
        python ..\..\tools\nro_info.py $NoImguiNro
    } finally {
        Remove-Item Env:ML_SWITCH_NO_IMGUI -ErrorAction SilentlyContinue
        Pop-Location
    }
}

# 3. Cross-verify all plugin imports against Switch Forge subsdk.elf exports
Write-Host "=== [3/4] Verifying NRO imports against Forge subsdk.elf ===" -ForegroundColor Cyan
python (Join-Path $Root "verify_symbol_link.py") (Join-Path $ForgeDir "subsdk.elf") $FullNro $NoImguiNro
if ($LASTEXITCODE -ne 0) { throw "Symbol resolution verification failed" }

# 4. Package ready-to-copy Atmosphere ZIPs
Write-Host "=== [4/4] Packaging Switch Atmosphere releases ===" -ForegroundColor Cyan

$GuideText = @"
MHGU 世界风格太刀 v1.3 - Switch 大气层（Atmosphere）适配版
适用游戏：美版 / 欧版 MHGU v1.4.0（Title ID: 0100770008dd8000，官方自带中文）
不适用：日版 MHXX（0100C3800049C000）

基于以下开源项目本地编译整合：
- 世界太刀 v1.3：https://github.com/CDD0321/MHGU-WORLD-STYLE-LONG-SWORD（原作 Akumi-xu / 二创 CDD0321）
- Switch 实机加载器：https://github.com/Fexty12573/forge PR #7（Lawrence-al）+ 符号兼容补丁

【安装步骤】
1. 强烈建议先使用 JKSV 备份存档！
2. 移出此前安装的其他替换太刀动作或旧版 Forge（exefs/subsdk9）MOD，避免冲突。
3. 将压缩包内的 atmosphere 文件夹直接解压覆盖到 Switch TF 卡根目录。
   请确认以下关键路径存在：
   - atmosphere/contents/0100770008dd8000/exefs/main.npdm
   - atmosphere/contents/0100770008dd8000/exefs/subsdk9
   - atmosphere/contents/0100770008dd8000/romfs/nativeNX/forge/config.ini
   - atmosphere/contents/0100770008dd8000/romfs/nativeNX/forge/fonts/Roboto-Medium.ttf
   - atmosphere/contents/0100770008dd8000/romfs/nativeNX/forge/shaders/compiled/imgui.fbin
   - atmosphere/contents/0100770008dd8000/romfs/nativeNX/plugins/mhw_ls_rebuild.nro
   - atmosphere/contents/0100770008dd8000/romfs/nativeNX/arc/forge/world_audio.arc
   - atmosphere/contents/0100770008dd8000/romfs/nativeNX/arc/forge/world_simple_fx.arc
4. 启动 MHGU 1.4.0，装备太刀，在道具箱「更改风格·狩技」中选中并装备「世界风格」。
5. 重新打开风格列表，光标停在「世界风格」上按 X 可切换 GU（R 气刃）或世界操作（ZR 气刃、R 收刀奔跑）。
6. 卸载前请先将太刀切回原生风格并保存，再删除 MOD 文件。

【排错提示】
- 启动或进任务后，Forge 会在 TF 卡根目录生成日志：sd:/forge-loader.log。
- 若完整版（含 ImGui 居合刀光/微光叠层）在实机上出现画面异常或掉帧，请改用同目录下的 NoImGui 兜底包（保留全部世界太刀动作、音效与原生粒子特效，仅关闭 ImGui 叠层）。
"@

function Build-AtmosphereZip([string]$NroPath, [string]$OutZipName, [string]$VariantNote) {
    $stage = Join-Path $DistDir ("stage_" + [System.IO.Path]::GetFileNameWithoutExtension($OutZipName))
    if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
    $baseContent = Join-Path $stage "atmosphere\contents\$TitleId"
    $exefs = Join-Path $baseContent "exefs"
    $romfs = Join-Path $baseContent "romfs"
    $forgeRomfs = Join-Path $romfs "nativeNX\forge"
    $pluginsDir = Join-Path $romfs "nativeNX\plugins"
    New-Item -ItemType Directory -Force -Path $exefs, $forgeRomfs, $pluginsDir | Out-Null

    # Copy ExeFS loader
    Copy-Item -Force (Join-Path $ForgeDir "subsdk.nso") (Join-Path $exefs "subsdk9")
    Copy-Item -Force (Join-Path $ForgeDir "main.npdm") (Join-Path $exefs "main.npdm")

    # Copy Forge runtime data (config, font, compiled NVN shader)
    Copy-Item -Force (Join-Path $ForgeDir "data\config.ini") (Join-Path $forgeRomfs "config.ini")
    Copy-Item -Recurse -Force (Join-Path $ForgeDir "data\fonts") (Join-Path $forgeRomfs "fonts")
    Copy-Item -Recurse -Force (Join-Path $ForgeDir "data\shaders") (Join-Path $forgeRomfs "shaders")

    # Copy ARC assets from extracted v1.3 release
    Copy-Item -Recurse -Force (Join-Path $Root "extracted\MHGU_WORLD_STYLE\romfs\nativeNX\arc") (Join-Path $romfs "nativeNX\arc")

    # Copy rebuilt NRO plugin
    Copy-Item -Force $NroPath (Join-Path $pluginsDir "mhw_ls_rebuild.nro")

    # Write guide
    Set-Content -Path (Join-Path $stage "Switch大气层安装说明.txt") -Value ($VariantNote + "`r`n`r`n" + $GuideText) -Encoding UTF8

    $outZip = Join-Path $DistDir $OutZipName
    if (Test-Path $outZip) { Remove-Item -Force $outZip }
    $pyCode = "import zipfile, pathlib, sys; src=pathlib.Path(sys.argv[1]); dst=pathlib.Path(sys.argv[2]); zf=zipfile.ZipFile(dst, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=6); [zf.write(f, f.relative_to(src).as_posix()) for f in sorted(src.rglob('*')) if f.is_file()]; zf.close(); print('Created', dst, dst.stat().st_size, 'bytes')"
    $pyExe = (python -c "import sys; print(sys.executable)").Trim()
    & $pyExe -c $pyCode $stage $outZip
    if ($LASTEXITCODE -ne 0) { throw "ZIP packaging failed for $OutZipName" }
}

Build-AtmosphereZip $FullNro "MHGU_WORLD_STYLE_v1.3_Switch_Atmosphere.zip" "【当前版本：完整版（含全部动作、音效、原生粒子特效 + ImGui 居合刀光/微光）】"
Build-AtmosphereZip $NoImguiNro "MHGU_WORLD_STYLE_v1.3_Switch_Atmosphere_NoImGui.zip" "【当前版本：NoImGui 兜底版（保留全部动作、音效与原生粒子特效，关闭 ImGui 叠层）】"

Write-Host "`n=== ALL BUILDS & PACKAGES SUCCEEDED ===" -ForegroundColor Green
Get-ChildItem $DistDir -Filter "*.zip" | Select-Object Name, Length, LastWriteTime

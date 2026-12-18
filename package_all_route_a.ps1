$ErrorActionPreference = "Stop"

$Root = $PSScriptRoot
$ForgeDir = Join-Path $Root "forge"
$DistDir = Join-Path $Root "dist"
$TitleId = "0100770008dd8000"
$PyExe = (python -c "import sys; print(sys.executable)").Trim()
$DebugGuide = Join-Path $DistDir "Switch实机调试排错指南.txt"

function Copy-TreeMerge([string]$SrcDir, [string]$DstDir, [string[]]$ExcludeTopDirs = @()) {
    $excludeArg = if ($ExcludeTopDirs.Count -gt 0) { $ExcludeTopDirs -join "," } else { "-" }
    $code = "import pathlib, shutil, sys; src=pathlib.Path(sys.argv[1]); dst=pathlib.Path(sys.argv[2]); raw=sys.argv[3] if len(sys.argv)>3 else ''; ex=set(x.lower() for x in raw.split(',') if x and x!='-'); dst.mkdir(parents=True, exist_ok=True); [((dst/f.relative_to(src)).parent.mkdir(parents=True, exist_ok=True), shutil.copy2(f, dst/f.relative_to(src))) for f in src.rglob('*') if f.is_file() and f.relative_to(src).parts[0].lower() not in ex]"
    & $PyExe -c $code $SrcDir $DstDir $excludeArg
    if ($LASTEXITCODE -ne 0) { throw "Copy-TreeMerge failed: $SrcDir -> $DstDir" }
}

function Copy-ForgeBase([string]$TargetContentDir) {
    $exefs = Join-Path $TargetContentDir "exefs"
    $forgeRomfs = Join-Path $TargetContentDir "romfs\nativeNX\forge"
    $pluginsDir = Join-Path $TargetContentDir "romfs\nativeNX\plugins"
    New-Item -ItemType Directory -Force -Path $exefs, $forgeRomfs, $pluginsDir | Out-Null

    Copy-Item -Force (Join-Path $ForgeDir "subsdk.nso") (Join-Path $exefs "subsdk9")
    Copy-Item -Force (Join-Path $ForgeDir "main.npdm") (Join-Path $exefs "main.npdm")
    Copy-Item -Force (Join-Path $ForgeDir "data\config.ini") (Join-Path $forgeRomfs "config.ini")
    Copy-TreeMerge (Join-Path $ForgeDir "data\fonts") (Join-Path $forgeRomfs "fonts")
    Copy-TreeMerge (Join-Path $ForgeDir "data\shaders") (Join-Path $forgeRomfs "shaders")
}

function Copy-ModVariant([string]$TargetContentDir, [string]$RomfsSourceDir, [string]$NroPath) {
    $srcNativeNX = Join-Path $RomfsSourceDir "nativeNX"
    if (-not (Test-Path $srcNativeNX)) {
        throw "Expected nativeNX folder under $RomfsSourceDir"
    }
    $dstNativeNX = Join-Path $TargetContentDir "romfs\nativeNX"
    # Merge all asset folders under nativeNX/ (arc, GUI, chS, eng, ...) while skipping plugins & forge
    Copy-TreeMerge $srcNativeNX $dstNativeNX @("plugins", "forge")
    # Install unified Switch Forge base + selected NRO plugin
    Copy-ForgeBase $TargetContentDir
    Copy-Item -Force $NroPath (Join-Path $dstNativeNX "plugins\mhw_ls_rebuild.nro")
}

function Make-Zip([string]$SrcDir, [string]$OutZip) {
    if (Test-Path $OutZip) { Remove-Item -Force $OutZip }
    $code = "import zipfile, pathlib, sys; src=pathlib.Path(sys.argv[1]); dst=pathlib.Path(sys.argv[2]); zf=zipfile.ZipFile(dst, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=6); [zf.write(f, f.relative_to(src).as_posix()) for f in sorted(src.rglob('*')) if f.is_file()]; zf.close(); print('Created', dst.name, f'{dst.stat().st_size/1048576:.2f} MB')"
    & $PyExe -c $code $SrcDir $OutZip
    if ($LASTEXITCODE -ne 0) { throw "Zip failed: $OutZip" }
}

$WorldRomfs = Join-Path $Root "extracted\MHGU_WORLD_STYLE\romfs"
$RiseRomfs = Join-Path $Root "refs\extracted_mhrs\romfs"
$WildsRomfs = Join-Path $Root "refs\extracted_wilds\atmosphere\contents\0100770008DD8000\romfs"

$Variants = @(
    @{ SmmName="01_World_LS_v1.3_NoImGui";    AtmZip="MHGU_WORLD_STYLE_v1.3_NoImGui_Switch_Atmosphere.zip";  Romfs=$WorldRomfs; Nro=(Join-Path $DistDir "mhw_ls_rebuild_no_imgui.nro") },
    @{ SmmName="02_Rise_Sunbreak_LS_v1.32";   AtmZip="MHGU_RISE_SUNBREAK_v1.32_Switch_Atmosphere.zip";       Romfs=$RiseRomfs;  Nro=(Join-Path $RiseRomfs "nativeNX\plugins\mhw_ls_rebuild.nro") },
    @{ SmmName="03_Wilds_LS_v0.353_FX311";    AtmZip="MHGU_WILDS_v0.353_FX311_Switch_Atmosphere.zip";        Romfs=$WildsRomfs; Nro=(Join-Path $WildsRomfs "nativeNX\plugins\mhw_ls_rebuild.nro") }
)

# 1. Build SimpleModManager all-in-one staging folder
$SmmStage = Join-Path $DistDir "stage_smm_all"
if (Test-Path $SmmStage) { Remove-Item -Recurse -Force $SmmStage }
New-Item -ItemType Directory -Force -Path $SmmStage | Out-Null
Copy-Item -Force $DebugGuide (Join-Path $SmmStage "Switch实机调试排错指南.txt")

foreach ($v in $Variants) {
    Write-Host "Staging $($v.SmmName)..."
    $smmContent = Join-Path $SmmStage ("mods\MHGU\" + $v.SmmName + "\contents\" + $TitleId)
    Copy-ModVariant $smmContent $v.Romfs $v.Nro

    if ($v.AtmZip) {
        $atmStage = Join-Path $DistDir ("stage_atm_" + $v.SmmName)
        if (Test-Path $atmStage) { Remove-Item -Recurse -Force $atmStage }
        $atmContent = Join-Path $atmStage ("atmosphere\contents\" + $TitleId)
        Copy-ModVariant $atmContent $v.Romfs $v.Nro
        Copy-Item -Force $DebugGuide (Join-Path $atmStage "Switch实机调试排错指南.txt")
        Make-Zip $atmStage (Join-Path $DistDir $v.AtmZip)
        Remove-Item -Recurse -Force $atmStage
    }
}

Write-Host "`nCreating SimpleModManager All-3-Styles bundle..."
$SmmZip = Join-Path $DistDir "MHGU_All3Styles_SimpleModManager_Switch.zip"
Make-Zip $SmmStage $SmmZip

# Refresh unzipped SMM directory in dist/ if present so no stale files remain
$UnzippedSmm = Join-Path $DistDir "MHGU_All3Styles_SimpleModManager_Switch"
if (Test-Path $UnzippedSmm) { Remove-Item -Recurse -Force $UnzippedSmm }
Move-Item -Force $SmmStage $UnzippedSmm

# Automated structural audit on all generated ZIPs
Write-Host "`nAuditing all generated ZIP structures..." -ForegroundColor Cyan
$AuditCode = @"
import hashlib, pathlib, struct, sys, zipfile, zlib

sys.path.insert(0, str(pathlib.Path(sys.argv[1]).parent / 'tools'))
from fix_lmt_events import audit_lmt_v67

dist = pathlib.Path(sys.argv[1])
tid = '0100770008dd8000'
bad_patterns = ('nativeNX/nativeNX', 'fonts/fonts', 'shaders/shaders')

def check_variant(zf, names, prefix, extra_required):
    for p in bad_patterns:
        hits = [n for n in names if p in n]
        if hits:
            raise AssertionError(f'Nested path bug ({p}) in {prefix}: {hits[:3]}')
    nros = [n for n in names if n.startswith(prefix) and n.endswith('.nro')]
    if nros != [f'{prefix}romfs/nativeNX/plugins/mhw_ls_rebuild.nro']:
        raise AssertionError(f'Unexpected NRO list in {prefix}: {nros}')
    base_req = [
        'exefs/subsdk9',
        'exefs/main.npdm',
        'romfs/nativeNX/forge/config.ini',
        'romfs/nativeNX/forge/fonts/Roboto-Medium.ttf',
        'romfs/nativeNX/forge/shaders/compiled/imgui.fbin',
        'romfs/nativeNX/plugins/mhw_ls_rebuild.nro',
        'romfs/nativeNX/arc/player/quest/w07.arc',
    ] + extra_required
    missing = [r for r in base_req if (prefix + r) not in names]
    if missing:
        raise AssertionError(f'Missing required files in {prefix}: {missing}')
    # Verify every ARC LMT v67 inside this variant has null34==0 and dup34==0
    for arc_name in sorted(n for n in names if n.startswith(prefix) and n.lower().endswith('.arc')):
        data = zf.read(arc_name)
        if len(data) < 12 or data[:4] != b'ARC\x00':
            continue
        _, _, cnt, _ = struct.unpack_from('<4sHHI', data, 0)
        pos = 12
        for i in range(cnt):
            _, cs, _, off = struct.unpack_from('<IIII', data, pos + 64)
            pos += 80
            raw = zlib.decompress(data[off:off+cs])
            if raw[:4] == b'LMT\x00':
                n34, d34, iss = audit_lmt_v67(raw)
                if n34 or d34 or iss:
                    raise AssertionError(f'LMT audit failed in {arc_name}[{i}]: null34={n34} dup34={d34} issues={iss}')

smm_zip = dist / 'MHGU_All3Styles_SimpleModManager_Switch.zip'
with zipfile.ZipFile(smm_zip) as zf:
    names = set(zf.namelist())
    specs = [
        ('01_World_LS_v1.3_NoImGui', ['romfs/nativeNX/arc/forge/world_audio.arc', 'romfs/nativeNX/arc/forge/world_simple_fx.arc', 'romfs/nativeNX/arc/weapon/w07/g00.arc']),
        ('02_Rise_Sunbreak_LS_v1.32', ['romfs/nativeNX/GUI/99_texture/RiseSpiritGauge.tex', 'romfs/nativeNX/arc/forge/rise_ls_core.arc', 'romfs/nativeNX/chS/arc/quest_chS.arc']),
        ('03_Wilds_LS_v0.353_FX311', ['romfs/nativeNX/arc/forge/world_audio.arc', 'romfs/nativeNX/arc/forge/world_simple_fx.arc', 'romfs/nativeNX/arc/weapon/w07/snd/mat.arc']),
    ]
    for name, extra in specs:
        check_variant(zf, names, f'mods/MHGU/{name}/contents/{tid}/', extra)

for zname, extra in [
    ('MHGU_WORLD_STYLE_v1.3_NoImGui_Switch_Atmosphere.zip', ['romfs/nativeNX/arc/forge/world_audio.arc', 'romfs/nativeNX/arc/weapon/w07/g00.arc']),
    ('MHGU_RISE_SUNBREAK_v1.32_Switch_Atmosphere.zip', ['romfs/nativeNX/GUI/99_texture/RiseSpiritGauge.tex', 'romfs/nativeNX/arc/forge/rise_ls_core.arc']),
    ('MHGU_WILDS_v0.353_FX311_Switch_Atmosphere.zip', ['romfs/nativeNX/arc/weapon/w07/snd/mat.arc']),
]:
    with zipfile.ZipFile(dist / zname) as zf:
        check_variant(zf, set(zf.namelist()), f'atmosphere/contents/{tid}/', extra)

print('AUDIT PASS: All 3 streamlined SMM variants + 3 standalone Atmosphere ZIPs + all LMT v67 tables verified clean!')
"@
$AuditFile = Join-Path $DistDir "_audit_zips.py"
Set-Content -Path $AuditFile -Value $AuditCode -Encoding UTF8
& $PyExe $AuditFile $DistDir
$AuditExit = $LASTEXITCODE
Remove-Item -Force $AuditFile -ErrorAction SilentlyContinue
if ($AuditExit -ne 0) { throw "ZIP structure audit failed!" }

Write-Host "`n=== All Route A Switch Atmosphere & SimpleModManager Packages Ready ===" -ForegroundColor Green
Get-ChildItem $DistDir -Filter "*.zip" | Select-Object Name, @{n='SizeMB';e={[math]::Round($_.Length/1MB,2)}}, LastWriteTime

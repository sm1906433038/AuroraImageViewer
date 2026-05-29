# package.ps1
# ---------------------------------------------------------------------------
# Bundle a self-contained portable zip of ImageViewer for distribution.
#
# Usage:
#   PS> .\scripts\package.ps1
#   PS> .\scripts\package.ps1 -Version 1.0.0
#
# Outputs:
#   dist\ImageViewer-<Version>-win64.zip
#   dist\ImageViewer-<Version>-win64\  (uncompressed staging)
# ---------------------------------------------------------------------------

[CmdletBinding()]
param(
    [string]$Version = '1.0.0',
    [string]$BuildDir = ''
)

$ErrorActionPreference = 'Stop'

function Write-Section($m) { Write-Host ""; Write-Host "==> $m" -ForegroundColor Cyan }
function Write-Ok($m)      { Write-Host "    [ok] $m" -ForegroundColor Green }
function Write-Warn($m)    { Write-Host "    [!]  $m" -ForegroundColor Yellow }
function Die($m)           { Write-Host "    [x]  $m" -ForegroundColor Red; exit 1 }

$ProjectRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
if (-not $BuildDir) { $BuildDir = Join-Path $ProjectRoot "build" }

# ---------- 0. Verify build -----------------------------------------------
Write-Section "Verifying build"
$exe = Join-Path $BuildDir "ImageViewer.exe"
if (-not (Test-Path $exe)) { Die "ImageViewer.exe not found at $exe — build first." }
Write-Ok "exe: $exe"

# ---------- 1. Prepare staging dir ----------------------------------------
$distDir   = Join-Path $ProjectRoot "dist"
$stageName = "ImageViewer-$Version-win64"
$stageDir  = Join-Path $distDir $stageName
$zipPath   = Join-Path $distDir "$stageName.zip"

Write-Section "Preparing staging dir"
if (Test-Path $stageDir) {
    Remove-Item -Recurse -Force $stageDir
}
New-Item -ItemType Directory -Force -Path $stageDir | Out-Null
Write-Ok "stage: $stageDir"

# ---------- 2. Copy build artifacts -> stage ------------------------------
Write-Section "Copying build artifacts"

# Main exe
Copy-Item -Path $exe -Destination $stageDir -Force
Write-Ok "ImageViewer.exe"

# Qt DLLs
$qtDlls = @('Qt6Core.dll','Qt6Gui.dll','Qt6Widgets.dll','Qt6Svg.dll','Qt6Network.dll')
foreach ($dll in $qtDlls) {
    $src = Join-Path $BuildDir $dll
    if (Test-Path $src) {
        Copy-Item -Path $src -Destination $stageDir -Force
        Write-Ok $dll
    }
}

# DirectX compiler DLLs (Qt6 may need them)
foreach ($dll in @('dxcompiler.dll','dxil.dll')) {
    $src = Join-Path $BuildDir $dll
    if (Test-Path $src) {
        Copy-Item -Path $src -Destination $stageDir -Force
        Write-Ok $dll
    }
}

# Qt plugin directories
$pluginDirs = @('platforms','imageformats','iconengines','styles','generic','networkinformation','tls')
foreach ($dir in $pluginDirs) {
    $src = Join-Path $BuildDir $dir
    if (Test-Path $src) {
        $dest = Join-Path $stageDir $dir
        Copy-Item -Path $src -Destination $dest -Recurse -Force
        $count = (Get-ChildItem $dest -File).Count
        Write-Ok "$dir/ ($count files)"
    }
}

# vc_redist (optional, for users without MSVC runtime)
$vcRedist = Join-Path $BuildDir "vc_redist.x64.exe"
if (Test-Path $vcRedist) {
    Copy-Item -Path $vcRedist -Destination $stageDir -Force
    Write-Ok "vc_redist.x64.exe (bundled for convenience)"
}

# ---------- 3. MSVC runtime DLLs (app-local) -----------------------------
Write-Section "Bundling MSVC runtime DLLs (app-local)"
$sysDir = "$env:SystemRoot\System32"
$msvcDlls = @(
    'vcruntime140.dll',
    'vcruntime140_1.dll',
    'msvcp140.dll',
    'msvcp140_1.dll',
    'msvcp140_2.dll'
)
foreach ($dll in $msvcDlls) {
    $src = Join-Path $sysDir $dll
    if (Test-Path $src) {
        Copy-Item -Path $src -Destination $stageDir -Force
        Write-Ok $dll
    } else {
        Write-Warn "Missing system $dll (skipping)"
    }
}

# ---------- 4. Generate README -------------------------------------------
Write-Section "Writing README.txt"
$readmeContent = @"
ImageViewer (图片查看器) v$Version
====================================

轻量级图片查看器，基于 Qt6 构建。

使用方法
--------
直接双击 ImageViewer.exe 即可运行。

支持格式：JPG / PNG / BMP / GIF / WEBP / ICO / SVG 等常见图片格式。

系统要求
--------
- Windows 10 / 11 (64-bit)
- 如果提示缺少 DLL，请运行附带的 vc_redist.x64.exe 安装 MSVC 运行时

快捷键
------
- 左/右方向键：上一张/下一张
- Ctrl+O：打开文件
- F11：全屏
- Ctrl+C：复制图片
- Delete：删除当前图片
- +/-：缩放
- Ctrl+0：适应窗口

"@

$readmePath = Join-Path $stageDir "README.txt"
$utf8Bom = New-Object System.Text.UTF8Encoding($true)
[System.IO.File]::WriteAllText($readmePath, $readmeContent, $utf8Bom)
Write-Ok "README.txt"

# ---------- 5. Zip --------------------------------------------------------
Write-Section "Creating zip archive"
if (Test-Path $zipPath) { Remove-Item -Force $zipPath }
Compress-Archive -Path (Join-Path $stageDir '*') -DestinationPath $zipPath -CompressionLevel Optimal -Force

$zipSize = (Get-Item $zipPath).Length
$stageBytes = (Get-ChildItem $stageDir -Recurse -File | Measure-Object Length -Sum).Sum
Write-Section "Done"
Write-Host ("    Stage : {0}  ({1:N1} MB)" -f $stageDir, ($stageBytes / 1MB))
Write-Host ("    Zip   : {0}  ({1:N1} MB)" -f $zipPath, ($zipSize / 1MB))
Write-Host ""
Write-Host "    Test on a clean Windows machine before distributing." -ForegroundColor Yellow
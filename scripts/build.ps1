# build.ps1
# Usage:
#   PS> .\build.ps1                # Release
#   PS> .\build.ps1 -Config Debug
#   PS> .\build.ps1 -Clean         # nuke build/ first
#   PS> .\build.ps1 -Run           # launch after build

[CmdletBinding()]
param(
    [ValidateSet('Release','Debug','RelWithDebInfo')]
    [string]$Config = 'Release',
    [switch]$Clean,
    [switch]$Run,
    [string]$QtRoot = $env:QT_ROOT
)

$ErrorActionPreference = 'Stop'
$ProjectRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
Set-Location $ProjectRoot

function Write-Section($m) { Write-Host ""; Write-Host "==> $m" -ForegroundColor Cyan }
function Write-Ok($m)      { Write-Host "    [ok] $m" -ForegroundColor Green }
function Die($m)           { Write-Host "    [x ] $m" -ForegroundColor Red; exit 1 }

# ---------- locate Qt ------------------------------------------------------
Write-Section "Locating Qt 6"
if (-not $QtRoot) {
    $candidates = @()
    foreach ($drv in 'C','D','E') {
        $root = "${drv}:\Qt"
        if (Test-Path $root) {
            $candidates += Get-ChildItem $root -Directory -ErrorAction SilentlyContinue |
                Where-Object { $_.Name -match '^6\.' } |
                ForEach-Object {
                    Get-ChildItem $_.FullName -Directory -ErrorAction SilentlyContinue |
                        Where-Object { $_.Name -eq 'msvc2022_64' -or $_.Name -eq 'msvc2019_64' }
                }
        }
    }
    if ($candidates.Count -eq 0) {
        Die "No Qt 6 found. Set `$env:QT_ROOT to your Qt kit folder."
    }
    $QtRoot = ($candidates | Sort-Object FullName -Descending | Select-Object -First 1).FullName
}
Write-Ok "Qt: $QtRoot"

# ---------- locate Visual Studio + import dev environment ------------------
Write-Section "Locating Visual Studio"
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) {
    Die "vswhere.exe not found — install Visual Studio with the C++ workload."
}
$vsPath = & $vswhere -latest -products * `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -property installationPath
if (-not $vsPath) { Die "VS with C++ tools not found." }
Write-Ok "VS:  $vsPath"

# Import dev environment
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    Write-Host "    Importing VS dev environment..."
    $vsDevCmd = Join-Path $vsPath "Common7\Tools\VsDevCmd.bat"
    if (-not (Test-Path $vsDevCmd)) { Die "VsDevCmd.bat missing at $vsDevCmd" }

    $cmdLine = "`"$vsDevCmd`" -arch=amd64 -host_arch=amd64 -no_logo && set"
    $envDump = & cmd.exe /d /c $cmdLine 2>&1
    if ($LASTEXITCODE -ne 0) { Die "VsDevCmd.bat failed" }
    foreach ($line in $envDump) {
        if ($line -match '^([^=]+)=(.*)$') {
            Set-Item -Path ("Env:" + $matches[1]) -Value $matches[2]
        }
    }
}
Write-Ok "cl.exe: $((Get-Command cl.exe).Source)"

# ---------- locate Ninja ---------------------------------------------------
Write-Section "Locating Ninja"
$ninja = Get-Command ninja.exe -ErrorAction SilentlyContinue
if (-not $ninja) {
    $vsNinja = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
    if (Test-Path $vsNinja) {
        $env:PATH = "$(Split-Path $vsNinja);$env:PATH"
        $ninja = Get-Command ninja.exe -ErrorAction SilentlyContinue
    }
}
if (-not $ninja) { Die "ninja.exe not found. Include 'C++ CMake tools' in VS Installer." }
Write-Ok "Ninja: $($ninja.Source)"

# ---------- locate CMake ---------------------------------------------------
Write-Section "Locating CMake"
$cmake = Get-Command cmake.exe -ErrorAction SilentlyContinue
if (-not $cmake) {
    $vsCMake = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
    if (Test-Path (Join-Path $vsCMake "cmake.exe")) {
        $env:PATH = "$vsCMake;$env:PATH"
        $cmake = Get-Command cmake.exe
    }
}
if (-not $cmake) { Die "cmake.exe not found." }
Write-Ok "CMake: $($cmake.Source)"

# ---------- configure ------------------------------------------------------
$buildDir = Join-Path $ProjectRoot "build"
if ($Clean -and (Test-Path $buildDir)) {
    Write-Section "Cleaning $buildDir"
    Remove-Item -Recurse -Force $buildDir
}

Write-Section "Configuring (Ninja, $Config)"
$qtPrefix = ($QtRoot -replace '\\','/')

& cmake -S . -B $buildDir -G "Ninja" `
    "-DCMAKE_BUILD_TYPE=$Config" `
    "-DCMAKE_PREFIX_PATH=$qtPrefix" `
    "-DCMAKE_C_COMPILER=cl" `
    "-DCMAKE_CXX_COMPILER=cl"

if ($LASTEXITCODE -ne 0) { Die "cmake configure failed" }

# ---------- build ----------------------------------------------------------
Write-Section "Building"
& cmake --build $buildDir -j
if ($LASTEXITCODE -ne 0) { Die "build failed" }

# ---------- done -----------------------------------------------------------
$exe = Join-Path $buildDir "ImageViewer.exe"
if (-not (Test-Path $exe)) {
    $found = Get-ChildItem $buildDir -Recurse -Filter ImageViewer.exe -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($found) { $exe = $found.FullName }
}

Write-Section "Done"
if (Test-Path $exe) {
    Write-Ok "Built: $exe"
    if ($Run) {
        Write-Section "Running"
        & $exe
    }
} else {
    Die "Build completed but ImageViewer.exe was not found under $buildDir"
}
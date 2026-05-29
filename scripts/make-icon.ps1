# make-icon.ps1 — Compile and run IconBuilder.cs
$ErrorActionPreference = 'Stop'

$ProjectRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$csFile = Join-Path $PSScriptRoot "IconBuilder.cs"
$exeFile = Join-Path $PSScriptRoot "IconBuilder.exe"
$srcPng = Join-Path $ProjectRoot "source-icon.png"
$outPng = Join-Path $ProjectRoot "resources\icons\app.png"
$outIco = Join-Path $ProjectRoot "resources\icons\app.ico"

if (-not (Test-Path -LiteralPath $srcPng)) {
    Write-Error "source-icon.png not found in project root"; exit 1
}

# Find csc.exe from .NET Framework
$csc = Join-Path $env:WINDIR "Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if (-not (Test-Path $csc)) {
    $csc = Join-Path $env:WINDIR "Microsoft.NET\Framework\v4.0.30319\csc.exe"
}
if (-not (Test-Path $csc)) {
    Write-Error "csc.exe not found"; exit 1
}

Write-Host "Compiling IconBuilder.cs..."
& $csc /nologo /optimize /out:"$exeFile" /r:System.Drawing.dll "$csFile"
if ($LASTEXITCODE -ne 0) { Write-Error "Compilation failed"; exit 1 }

Write-Host "Running IconBuilder..."
& "$exeFile" "$srcPng" "$outPng" "$outIco"
if ($LASTEXITCODE -ne 0) { Write-Error "IconBuilder failed"; exit 1 }

Remove-Item "$exeFile" -ErrorAction SilentlyContinue
Write-Host "Done!"
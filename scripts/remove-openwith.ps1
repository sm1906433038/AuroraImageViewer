# Remove Python ImageViewer.exe from Windows "Open with" list
# Targets the application registration under HKCU

$ErrorActionPreference = 'SilentlyContinue'

# 1. Remove application registration
$appKey = "HKCU:\Software\Classes\Applications\ImageViewer.exe"
if (Test-Path $appKey) {
    Remove-Item $appKey -Recurse -Force
    Write-Host "[ok] Removed: $appKey" -ForegroundColor Green
} else {
    Write-Host "[--] Not found: $appKey" -ForegroundColor Yellow
}

# 2. Remove from FileExts OpenWithList for common image extensions
$exts = @(".png",".jpg",".jpeg",".bmp",".gif",".tiff",".tif",".webp",".ico")
foreach ($ext in $exts) {
    $listKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\$ext\OpenWithList"
    if (Test-Path $listKey) {
        $props = Get-ItemProperty $listKey
        foreach ($name in ($props.PSObject.Properties | Where-Object { $_.Name -match '^[a-z]$' })) {
            if ($name.Value -eq "ImageViewer.exe") {
                Remove-ItemProperty -Path $listKey -Name $name.Name -Force
                Write-Host "[ok] Removed ImageViewer.exe from $ext OpenWithList" -ForegroundColor Green
            }
        }
    }
}

# 3. Remove from OpenWithProgids if present
foreach ($ext in $exts) {
    $progKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\$ext\OpenWithProgids"
    if (Test-Path $progKey) {
        $props = Get-ItemProperty $progKey
        foreach ($name in ($props.PSObject.Properties | Where-Object { $_.Name -like "*ImageViewer*" })) {
            Remove-ItemProperty -Path $progKey -Name $name.Name -Force
            Write-Host "[ok] Removed $($name.Name) from $ext OpenWithProgids" -ForegroundColor Green
        }
    }
}

# 4. Remove from HKCU Classes file type handlers
foreach ($ext in $exts) {
    $handlerKey = "HKCU:\Software\Classes\$ext\OpenWithList\ImageViewer.exe"
    if (Test-Path $handlerKey) {
        Remove-Item $handlerKey -Recurse -Force
        Write-Host "[ok] Removed: $handlerKey" -ForegroundColor Green
    }
}

Write-Host ""
Write-Host "Done. Changes take effect after Explorer refreshes." -ForegroundColor Cyan
Write-Host "You may need to restart Explorer or log out/in for full effect." -ForegroundColor Cyan
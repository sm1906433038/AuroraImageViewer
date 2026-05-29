# publish-release.ps1 — create GitHub Release and upload the zip.
# Requires: git credential manager with github.com login.

[CmdletBinding()]
param(
    [string]$Tag     = 'v1.0.0',
    [string]$ZipPath = '',
    [string]$Repo    = 'sm1906433038/AuroraImageViewer'
)

$ErrorActionPreference = 'Stop'
$ProjectRoot = Resolve-Path (Join-Path $PSScriptRoot '..')
if (-not $ZipPath) {
    $version = $Tag -replace '^v', ''
    $ZipPath = Join-Path $ProjectRoot "dist\ImageViewer-$version-win64.zip"
}
if (-not (Test-Path -LiteralPath $ZipPath)) {
    throw "Zip not found: $ZipPath — run scripts\package.ps1 first."
}

function Get-GitHubToken {
    $input = "protocol=https`nhost=github.com`n`n"
    $out = $input | git credential fill 2>&1 | Out-String
    if ($out -match 'password=(.+)') { return $Matches[1].Trim() }
    throw 'Could not read GitHub token from git credential manager.'
}

function Invoke-GitHubApi {
    param(
        [string]$Method,
        [string]$Uri,
        [object]$Body = $null,
        [hashtable]$ExtraHeaders = @{}
    )
    $headers = @{
        Authorization = "Bearer $script:Token"
        Accept        = 'application/vnd.github+json'
        'X-GitHub-Api-Version' = '2022-11-28'
        'User-Agent'  = 'AuroraImageViewer-release-script'
    }
    foreach ($k in $ExtraHeaders.Keys) { $headers[$k] = $ExtraHeaders[$k] }

    $params = @{
        Method  = $Method
        Uri     = $Uri
        Headers = $headers
    }
    if ($null -ne $Body) {
        $json = $Body | ConvertTo-Json -Depth 6 -Compress
        $utf8 = New-Object System.Text.UTF8Encoding $false
        $params['Body'] = $utf8.GetBytes($json)
        $params['ContentType'] = 'application/json; charset=utf-8'
    }
    return Invoke-RestMethod @params
}

Write-Host "==> Reading GitHub credentials" -ForegroundColor Cyan
$script:Token = Get-GitHubToken
Write-Host "    [ok] token acquired" -ForegroundColor Green

$zipName = [IO.Path]::GetFileName($ZipPath)
$zipSize = (Get-Item -LiteralPath $ZipPath).Length
Write-Host "==> Asset: $zipName ($([math]::Round($zipSize/1MB,1)) MB)" -ForegroundColor Cyan

$tmplPath = Join-Path $PSScriptRoot 'templates\RELEASE.template.md'
$releaseBody = (Get-Content -Raw -Encoding UTF8 -Path $tmplPath)
$releaseBody = $releaseBody.Replace('{{TAG}}', $Tag).Replace('{{ZIP_NAME}}', $zipName)

# Existing release?
$release = $null
try {
    $release = Invoke-GitHubApi -Method GET -Uri "https://api.github.com/repos/$Repo/releases/tags/$Tag"
    Write-Host "    [ok] release $Tag already exists (id=$($release.id))" -ForegroundColor Green
} catch {
    Write-Host "==> Creating release $Tag" -ForegroundColor Cyan
    $body = @{
        tag_name = $Tag
        name     = "AuroraImageViewer $Tag"
        body     = $releaseBody
        draft      = $false
        prerelease = $false
    }
    $release = Invoke-GitHubApi -Method POST -Uri "https://api.github.com/repos/$Repo/releases" -Body $body
    Write-Host "    [ok] created release id=$($release.id)" -ForegroundColor Green
}

# Asset already attached?
$existing = @()
if ($release.assets) { $existing = $release.assets }
$dup = $existing | Where-Object { $_.name -eq $zipName }
if ($dup) {
    Write-Host "==> Removing old asset: $zipName" -ForegroundColor Yellow
    Invoke-GitHubApi -Method DELETE -Uri "https://api.github.com/repos/$Repo/releases/assets/$($dup.id)"
}

Write-Host "==> Uploading asset (may take a moment)..." -ForegroundColor Cyan
$uploadUrl = $release.upload_url -replace '\{.*$', "?name=$zipName"
$uploadHeaders = @{
    Authorization = "Bearer $script:Token"
    Accept        = 'application/vnd.github+json'
    'Content-Type' = 'application/octet-stream'
    'User-Agent'  = 'AuroraImageViewer-release-script'
}

$resp = Invoke-WebRequest -Method POST -Uri $uploadUrl -Headers $uploadHeaders `
    -InFile $ZipPath -TimeoutSec 3600 -UseBasicParsing
Write-Host "    [ok] upload HTTP $($resp.StatusCode)" -ForegroundColor Green

$releaseUrl = "https://github.com/$Repo/releases/tag/$Tag"
Write-Host ""
Write-Host "Done: $releaseUrl" -ForegroundColor Cyan
# Run from a Windows checkout. Supply -Archive to use the original RAR offline.
[CmdletBinding()]
param([string]$Archive)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$bundle = Get-Content -LiteralPath (Join-Path $root 'runtime-assets.json') -Raw | ConvertFrom-Json
$missing = @()
foreach ($entry in $bundle.files) {
    if ($entry.path -notmatch '^(data|images|models|previews|sfx|sounds|textures)/[a-zA-Z0-9_./-]+$' -or $entry.path.Contains('..')) {
        throw "Invalid asset path $($entry.path)"
    }
    $target = Join-Path $root $entry.path
    if (Test-Path -LiteralPath $target) {
        if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $entry.sha256) {
            throw "Local asset differs. Move it aside before retrying: $target"
        }
    } else { $missing += $entry }
}
if (!$missing.Count) { Write-Host "All $($bundle.files.Count) shared assets verified."; return }
$stage = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ('exolab-' + [guid]::NewGuid().ToString('N')))
try {
    if (!$Archive) {
        $Archive = Join-Path $stage.FullName 'release.rar'
        Invoke-WebRequest -UseBasicParsing -Uri $bundle.url -OutFile $Archive
    }
    $Archive = (Resolve-Path -LiteralPath $Archive).Path
    if ((Get-FileHash -LiteralPath $Archive -Algorithm SHA256).Hash -ne $bundle.sha256) {
        throw 'Archive checksum mismatch. Use the original EXOLab v0.14.250 RAR.'
    }
    $unrar = Join-Path $env:ProgramFiles 'WinRAR\UnRAR.exe'
    if (Get-Command tar.exe -ErrorAction SilentlyContinue) {
        & tar.exe -xf $Archive -C $stage.FullName
    } elseif (Test-Path -LiteralPath $unrar) {
        & $unrar x -o- -idq $Archive ($stage.FullName + '\')
    } else { throw 'Install WinRAR or use Windows tar with RAR5 support.' }
    if ($LASTEXITCODE -ne 0) { throw 'Could not unpack the release archive.' }
    foreach ($entry in $missing) {
        $file = Join-Path $stage.FullName $entry.path
        if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $entry.sha256) {
            throw "Unexpected asset contents: $($entry.path)"
        }
    }
    foreach ($entry in $missing) {
        $target = Join-Path $root $entry.path
        [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target)) | Out-Null
        [IO.File]::Copy((Join-Path $stage.FullName $entry.path), $target, $false)
    }
    Write-Host "Restored $($missing.Count) shared assets. All $($bundle.files.Count) verified."
} finally {
    $tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd('\')
    if ($stage.Parent.FullName.TrimEnd('\') -eq $tempRoot -and $stage.Name -match '^exolab-[0-9a-f]{32}$') {
        Remove-Item -LiteralPath $stage.FullName -Recurse -Force
    }
}

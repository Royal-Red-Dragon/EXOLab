# Run from a Windows checkout. Supply -Archive to use the original RAR offline.
[CmdletBinding()]
param([string]$Archive)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$bundle = Get-Content -LiteralPath (Join-Path $root 'runtime-assets.json') -Raw | ConvertFrom-Json
# The Scout is part of this checkout. Never take these three files from the older public release.
foreach ($entry in $bundle.branchFiles) {
    if ($entry.path -notmatch '^(data/9ba626afa44a3aa3\.patch_47(\.gpu_resources|\.stream)?|src/assets/scout07/Scout07_R5\.blend)$') {
        throw "Unexpected Scout file $($entry.path)"
    }
    $file = Join-Path $root $entry.path
    if ($entry.parts -and !(Test-Path -LiteralPath $file)) {
        # Assemble beside the destination. Never replace a locally edited file.
        $temporary = $file + '.' + [guid]::NewGuid().ToString('N') + '.tmp'
        $output = [IO.File]::Open($temporary, 'CreateNew', 'Write', 'None')
        try {
            try {
                foreach ($part in $entry.parts) {
                    if ($part -notmatch '^src/assets/scout07/parts/[A-Za-z0-9_.]+[.][0-9]{3}$') {
                        throw "Invalid Scout part $part"
                    }
                    $inputFile = [IO.File]::OpenRead((Join-Path $root $part))
                    try { $inputFile.CopyTo($output) } finally { $inputFile.Dispose() }
                }
            } finally { $output.Dispose() }
            if ((Get-FileHash -LiteralPath $temporary -Algorithm SHA256).Hash -ne $entry.sha256) {
                throw "Check the numbered files for $($entry.path). The assembled checksum differs."
            }
            [IO.File]::Move($temporary, $file)
        } finally {
            if (Test-Path -LiteralPath $temporary) { Remove-Item -LiteralPath $temporary }
        }
    }
    if (!(Test-Path -LiteralPath $file -PathType Leaf) -or
        (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $entry.sha256) {
        throw "Missing or changed Scout 07 file $($entry.path). Restore it from this development revision and retry."
    }
}
Write-Host "Scout 07 R8 verified."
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

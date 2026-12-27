# 2Fast deploy - put the latest build where the game actually loads it.
#
#   powershell -ExecutionPolicy Bypass -File deploy.ps1            build, then deploy
#   powershell -ExecutionPolicy Bypass -File deploy.ps1 -NoBuild   deploy what is on disk
#   powershell -ExecutionPolicy Bypass -File deploy.ps1 -Test      build, ctest, then deploy
#
# Where things go:
#   D:\cheeze\2Fast            always refreshed (the artifacts folder).
#   live-targets.txt           one folder path per line; '#' starts a comment.
#                             Put your runner's mods/plugins folder here and every
#                             deploy drops the latest 2Fast.asi + loader into it.
#
# If live-targets.txt has no usable entries the script scans the usual spots for a
# runner mods folder and tells you what it found, so you can wire it up once.

[CmdletBinding()]
param(
    [switch]$NoBuild,
    [switch]$Test
)

$ErrorActionPreference = 'Stop'
$repo      = $PSScriptRoot
$buildDir  = Join-Path $repo 'build'
$release   = Join-Path $buildDir 'Release'
$artifacts = 'D:\cheeze\2Fast'
$cmake     = 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'

function Sync-Artifacts([string]$Destination) {
    if ([string]::IsNullOrWhiteSpace($Destination)) { return }
    if (-not (Test-Path -LiteralPath $Destination)) {
        New-Item -ItemType Directory -Path $Destination -Force | Out-Null
    }
    Copy-Item -LiteralPath (Join-Path $release '2Fast.asi') -Destination (Join-Path $Destination '2Fast.asi') -Force
    $loader = Join-Path $release '2FastLoader.exe'
    if (Test-Path -LiteralPath $loader) {
        Copy-Item -LiteralPath $loader -Destination (Join-Path $Destination '2FastLoader.exe') -Force
    }
    $dll = Join-Path $release '2Fast.dll'
    if (Test-Path -LiteralPath $dll) {
        Copy-Item -LiteralPath $dll -Destination (Join-Path $Destination '2Fast.dll') -Force
    }
    $size = (Get-Item -LiteralPath (Join-Path $Destination '2Fast.asi')).Length
    Write-Host ("  deployed 2Fast.asi ({0:N0} bytes) -> {1}" -f $size, $Destination)
}

# ---- build -----------------------------------------------------------------
if (-not $NoBuild) {
    Write-Host 'building (Release)...'
    & $cmake --build $buildDir --config Release
    if ($LASTEXITCODE -ne 0) { throw "cmake build failed (exit $LASTEXITCODE)" }
}

if (-not (Test-Path -LiteralPath (Join-Path $release '2Fast.asi'))) {
    throw "no 2Fast.asi found in $release - run without -NoBuild first."
}

if ($Test) {
    $ctest = Join-Path (Split-Path $cmake) 'ctest.exe'
    Write-Host 'running ctest...'
    & $ctest --test-dir $buildDir -C Release --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw "ctest failed (exit $LASTEXITCODE)" }
}

# ---- deploy ----------------------------------------------------------------
Write-Host 'deploying...'
Sync-Artifacts $artifacts

$targetsFile = Join-Path $repo 'live-targets.txt'
$targets = @()
if (Test-Path -LiteralPath $targetsFile) {
    Get-Content -LiteralPath $targetsFile | ForEach-Object {
        $line = $_.Trim()
        if ($line -and -not $line.StartsWith('#')) { $targets += $line }
    }
}

if ($targets.Count -gt 0) {
    foreach ($t in $targets) { Sync-Artifacts $t }
} else {
    # No live target wired up yet. Look in the usual places so the user can point
    # live-targets.txt at one instead of editing the script.
    Write-Host 'no live targets configured - scanning for a runner mods folder...'
    $candidates = @()
    foreach ($root in @('D:\', 'C:\Users\Administrator\Documents')) {
        if (-not (Test-Path -LiteralPath $root)) { continue }
        Get-ChildItem -LiteralPath $root -Directory -ErrorAction SilentlyContinue | ForEach-Object {
            foreach ($sub in @('mods', 'plugins', 'scripts')) {
                $p = Join-Path $_.FullName $sub
                if (Test-Path -LiteralPath $p) { $candidates += $p }
            }
        }
    }
    if ($candidates.Count -gt 0) {
        Write-Host '  found candidate folders:'
        $candidates | ForEach-Object { Write-Host ("    {0}" -f $_) }
        Write-Host '  add the one your runner loads ASI from to live-targets.txt.'
    } else {
        Write-Host '  nothing found yet. Once your runner (vodka/larp) is set up,'
        Write-Host '  put its mods/plugins folder path into live-targets.txt.'
    }
}

Write-Host 'done.'

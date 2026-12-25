[CmdletBinding()]
param(
    [string]$BuildDir = 'build',
    [string]$Configuration = 'Release',
    [string]$OutputDir = 'bin/dist'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

function Resolve-ProjectPath([string]$path) {
    [System.IO.Path]::GetFullPath([System.IO.Path]::Combine($root, $path))
}

$version = & (Join-Path $PSScriptRoot 'version.ps1')
$plugin = Join-Path (Resolve-ProjectPath $BuildDir) "$Configuration\2Fast.asi"
if (-not (Test-Path -LiteralPath $plugin)) {
    throw "No build found at $plugin. Build the $Configuration configuration first."
}

$loader = Join-Path (Resolve-ProjectPath $BuildDir) "$Configuration\2FastLoader.exe"
if (-not (Test-Path -LiteralPath $loader)) {
    throw "No standalone loader found at $loader. Build the $Configuration configuration first."
}

$output = Resolve-ProjectPath $OutputDir
$name = "2Fast-$version-windows-x64"
$staging = Join-Path $output $name
$archive = Join-Path $output "$name.zip"
$loosePlugin = Join-Path $output '2Fast.asi'
$looseLoader = Join-Path $output '2FastLoader.exe'
$checksums = Join-Path $output 'SHA256SUMS.txt'
$manifest = Join-Path $output 'update.json'

$cmakeText = Get-Content -Raw -LiteralPath (Join-Path $root 'CMakeLists.txt')
function Get-CMakeValue([string]$name) {
    $match = [regex]::Match($cmakeText, "set\(\s*$name\s+`"?([^`"\s)]+)`"?\s*\)")
    if (-not $match.Success) {
        throw "Could not find $name in CMakeLists.txt"
    }
    $match.Groups[1].Value
}
$viseAbi = "$(Get-CMakeValue 'FAST_VISE_ABI_MAJOR').$(Get-CMakeValue 'FAST_VISE_ABI_MINOR')"
$gameBuild = Get-CMakeValue 'FAST_GAME_BUILD'

foreach ($path in @($staging, $archive, $loosePlugin, $looseLoader, $checksums, $manifest)) {
    if (Test-Path -LiteralPath $path) {
        Remove-Item -LiteralPath $path -Recurse -Force
    }
}
New-Item -ItemType Directory -Path $staging -Force | Out-Null

$bundle = [ordered]@{
    'documentation\installation.md' = 'INSTALL.md'
    'CHANGELOG.md'                  = 'CHANGELOG.md'
    'LICENSE'                       = 'LICENSE.txt'
    'THIRD_PARTY_NOTICES.md'        = 'THIRD_PARTY_NOTICES.md'
}
Copy-Item -LiteralPath $plugin -Destination $staging
Copy-Item -LiteralPath $loader -Destination $staging
foreach ($file in $bundle.GetEnumerator()) {
    Copy-Item -LiteralPath (Join-Path $root $file.Key) -Destination (Join-Path $staging $file.Value)
}

Compress-Archive -Path (Join-Path $staging '*') -DestinationPath $archive
Copy-Item -LiteralPath $plugin -Destination $loosePlugin
Copy-Item -LiteralPath $loader -Destination $looseLoader
Remove-Item -LiteralPath $staging -Recurse -Force

$sums = foreach ($file in @($archive, $loosePlugin, $looseLoader)) {
    $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
    "$hash  $(Split-Path -Leaf $file)"
}
[System.IO.File]::WriteAllText($checksums, (($sums -join "`n") + "`n"))

$update = [ordered]@{
    version    = $version
    asset      = '2Fast.asi'
    sha256     = (Get-FileHash -LiteralPath $loosePlugin -Algorithm SHA256).Hash.ToLowerInvariant()
    vise_abi   = $viseAbi
    game_build = $gameBuild
}
[System.IO.File]::WriteAllText($manifest, (($update | ConvertTo-Json) + "`n"))

Write-Host "Packaged 2Fast $version"
Get-ChildItem -LiteralPath $output -File | ForEach-Object { Write-Host "  $($_.FullName)" }

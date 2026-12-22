$ErrorActionPreference = 'Stop'

$cmakeLists = Join-Path (Split-Path -Parent $PSScriptRoot) 'CMakeLists.txt'
$match = [regex]::Match((Get-Content -Raw -LiteralPath $cmakeLists), 'project\(\s*2Fast\s+VERSION\s+(\d+\.\d+\.\d+)')
if (-not $match.Success) {
    throw "Could not find the 2Fast project version in $cmakeLists"
}
$match.Groups[1].Value

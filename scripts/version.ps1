$ErrorActionPreference = 'Stop'

$cmakeLists = Join-Path (Split-Path -Parent $PSScriptRoot) 'CMakeLists.txt'
$match = [regex]::Match((Get-Content -Raw -LiteralPath $cmakeLists), 'project\(\s*Veyron\s+VERSION\s+(\d+\.\d+\.\d+)')
if (-not $match.Success) {
    throw "Could not find the Veyron project version in $cmakeLists"
}
$match.Groups[1].Value

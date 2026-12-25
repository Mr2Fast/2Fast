[CmdletBinding()]
param(
    [string]$Version,
    [string]$Checksums,
    [string]$Repository = $env:GITHUB_REPOSITORY,
    [string]$OutputPath = 'bin/dist/release-notes.md'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

if (-not $Version) {
    $Version = & (Join-Path $PSScriptRoot 'version.ps1')
}
if (-not $Repository) {
    $Repository = 'Mr2Fast/2Fast'
}

$heading = "## [$Version]"
$section = $null
foreach ($line in Get-Content -Encoding UTF8 -LiteralPath (Join-Path $root 'CHANGELOG.md')) {
    $startsSection = $line.StartsWith('## [')
    $startsLinks = $line -match '^\[[^\]]+\]:\s'
    if ($null -ne $section -and ($startsSection -or $startsLinks)) {
        break
    }
    if ($startsSection -and $line.StartsWith($heading)) {
        $section = New-Object System.Collections.Generic.List[string]
        continue
    }
    if ($null -ne $section) {
        $section.Add($line)
    }
}

$changes = if ($null -ne $section) { ($section -join "`n").Trim() } else { '' }
if (-not $changes) {
    throw "CHANGELOG.md has no entry for $Version. Add a '$heading - YYYY-MM-DD' section first."
}

$guide = "https://github.com/$Repository/blob/v$Version/documentation/installation.md"
$notes = New-Object System.Collections.Generic.List[string]
$notes.Add($changes)
$notes.Add('')
$notes.Add('## Install')
$notes.Add('')
$notes.Add("1. Download ``2Fast-$Version-windows-x64.zip`` and extract it.")
$notes.Add('2. Close the game, then copy `2Fast.asi` into your VISE `plugins` folder.')
$notes.Add('   Without VISE, run the `2FastLoader.exe` from the zip while the game is running; it injects the plugin and opens the menu on its own.')
$notes.Add('3. Start the game, story mode or an online session, and press **Insert** to open the menu.')
$notes.Add('')
$notes.Add("To update, replace ``2Fast.asi`` and keep ``2Fast.ini``. See the [installation guide]($guide) for requirements and removal.")

if ($Checksums) {
    $notes.Add('')
    $notes.Add('## SHA-256')
    $notes.Add('')
    $notes.Add('```text')
    foreach ($line in Get-Content -Encoding UTF8 -LiteralPath ([System.IO.Path]::Combine($root, $Checksums))) {
        if ($line.Trim()) {
            $notes.Add($line.Trim())
        }
    }
    $notes.Add('```')
}

$destination = [System.IO.Path]::GetFullPath([System.IO.Path]::Combine($root, $OutputPath))
New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
[System.IO.File]::WriteAllText($destination, (($notes -join "`n") + "`n"), (New-Object System.Text.UTF8Encoding $false))
Write-Host "Wrote release notes for $Version to $destination"

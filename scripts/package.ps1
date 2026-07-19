param(
    [ValidateSet('Release')]
    [string]$Configuration = 'Release'
)

$ErrorActionPreference = 'Stop'

$sourceRoot = Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot 'build.ps1') -Configuration $Configuration

$buildDirectory = Join-Path $sourceRoot 'build\release-vendored'
$distribution = Join-Path $sourceRoot 'dist'
New-Item -ItemType Directory -Force -Path $distribution | Out-Null

$installerName = 'MIO-QoL-Installer-v1.3.1.exe'
$installer = Join-Path $buildDirectory $installerName
$dll = Join-Path $buildDirectory 'mio-qol.dll'
foreach ($required in @($installer, $dll)) {
    if (-not (Test-Path -LiteralPath $required)) {
        throw "Release artifact was not found: $required"
    }
}

Copy-Item -LiteralPath $installer -Destination $distribution -Force
Copy-Item -LiteralPath $dll -Destination $distribution -Force
Copy-Item -LiteralPath (Join-Path $sourceRoot 'mod.json') `
    -Destination $distribution -Force

$artifactNames = @($installerName, 'mio-qol.dll', 'mod.json')
$hashLines = foreach ($name in $artifactNames) {
    $artifact = Join-Path $distribution $name
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $artifact).Hash
    "$hash  $name"
}
$hashFile = Join-Path $distribution 'SHA256SUMS.txt'
[System.IO.File]::WriteAllLines(
    $hashFile,
    $hashLines,
    [System.Text.UTF8Encoding]::new($false)
)

Write-Host "Release package: $distribution"
$hashLines | ForEach-Object { Write-Host $_ }

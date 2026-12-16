param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Release'
)

$ErrorActionPreference = 'Stop'

$sourceRoot = Split-Path -Parent $PSScriptRoot
$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) {
    throw 'Visual Studio Installer (vswhere.exe) was not found.'
}

$vsRoot = & $vswhere -latest -products * `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -property installationPath
if (-not $vsRoot) {
    throw 'A Visual Studio C++ Build Tools installation was not found.'
}

$devCmd = Join-Path $vsRoot 'Common7\Tools\VsDevCmd.bat'
$cmake = Join-Path $vsRoot `
    'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$ninjaDirectory = Join-Path $vsRoot `
    'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja'
$ninja = Join-Path $ninjaDirectory 'ninja.exe'
foreach ($required in @($devCmd, $cmake, $ninja)) {
    if (-not (Test-Path -LiteralPath $required)) {
        throw "Required build tool was not found: $required"
    }
}

$environment = & $env:ComSpec /d /s /c `
    "`"$devCmd`" -no_logo -arch=x64 -host_arch=x64 && set"
foreach ($line in $environment) {
    if ($line -match '^([^=]+)=(.*)$') {
        Set-Item -Path "Env:$($matches[1])" -Value $matches[2]
    }
}

$env:PATH = "$ninjaDirectory;$env:PATH"

$buildDirectory = Join-Path $sourceRoot `
    "build\$($Configuration.ToLowerInvariant())-vendored"

& $cmake -S $sourceRoot -B $buildDirectory -G Ninja `
    "-DCMAKE_BUILD_TYPE=$Configuration" `
    "-DCMAKE_MAKE_PROGRAM=$ninja"
if ($LASTEXITCODE -ne 0) {
    throw "CMake configuration failed with exit code $LASTEXITCODE."
}

& $cmake --build $buildDirectory --config $Configuration
if ($LASTEXITCODE -ne 0) {
    throw "Build failed with exit code $LASTEXITCODE."
}

$version = (Select-String -LiteralPath (Join-Path $sourceRoot 'CMakeLists.txt') `
    -Pattern 'project\(MioQolMod VERSION ([0-9]+\.[0-9]+\.[0-9]+)').Matches.Groups[1].Value
Write-Host "Built: $buildDirectory\mio-qol.dll"
if ($Configuration -eq 'Release') {
    Write-Host "Built: $buildDirectory\MIO-QoL-Installer-v$version.exe"
}

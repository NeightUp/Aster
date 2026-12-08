param(
    [ValidateSet('debug', 'release')]
    [string]$Preset = 'debug'
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$toolRoot = Join-Path $projectRoot '.tools'
$compilerBin = Join-Path $toolRoot 'llvm-mingw-20261202-ucrt-x86_64\bin'
$cmakeBin = Join-Path $toolRoot 'cmake-4.5.1-windows-x86_64\bin'
$ninjaBin = Join-Path $toolRoot 'ninja'
foreach ($tool in @("$compilerBin\clang++.exe", "$cmakeBin\cmake.exe", "$ninjaBin\ninja.exe")) {
    if (-not (Test-Path -LiteralPath $tool)) {
        throw "Missing $tool. Run ./tools/Bootstrap.ps1 first, or use CMake directly with your own compiler."
    }
}
$previousPath = $env:PATH
Push-Location $projectRoot
try {
    $env:PATH = "$compilerBin;$cmakeBin;$ninjaBin;$previousPath"
    & "$cmakeBin\cmake.exe" --preset $Preset "-DCMAKE_CXX_COMPILER=$compilerBin/clang++.exe"
    if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
    & "$cmakeBin\cmake.exe" --build --preset $Preset
    if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
    & "$cmakeBin\ctest.exe" --preset $Preset
    if ($LASTEXITCODE -ne 0) { throw 'Tests failed' }
} finally {
    $env:PATH = $previousPath
    Pop-Location
}

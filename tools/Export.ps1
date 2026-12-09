param(
    [Parameter(Mandatory = $true)][string]$Project,
    [Parameter(Mandatory = $true)][string]$Recipe,
    [Parameter(Mandatory = $true)][string]$Output,
    [ValidateSet('debug', 'release')][string]$Preset = 'release'
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$projectFile = (Resolve-Path -LiteralPath $Project).Path
$recipeFile = (Resolve-Path -LiteralPath $Recipe).Path
$outputFile = [System.IO.Path]::GetFullPath($Output)
$compilerRoot = Join-Path $projectRoot '.tools/llvm-mingw-20261202-ucrt-x86_64'
$cmakeBin = Join-Path $projectRoot '.tools/cmake-4.5.1-windows-x86_64/bin'
$cmake = Join-Path $cmakeBin 'cmake.exe'
$buildRoot = Join-Path $projectRoot "build/$Preset"
$configuration = if ($Preset -eq 'debug') { 'Debug' } else { 'Release' }
foreach ($required in @($cmake, (Join-Path $buildRoot 'CMakeCache.txt'))) {
    if (-not (Test-Path -LiteralPath $required)) {
        throw "Missing $required. Run ./tools/Bootstrap.ps1 and ./tools/Build.ps1 -Preset $Preset first."
    }
}
$previousPath = $env:PATH
try {
    $env:PATH = "$(Join-Path $compilerRoot 'bin');$cmakeBin;$previousPath"
    & $cmake -S $projectRoot -B $buildRoot -DASTER_BUILD_GRAPHICS=ON -DASTER_STATIC_MINGW_RUNTIME=ON
    if ($LASTEXITCODE -ne 0) { throw 'Export runtime configuration failed' }
    $pythonEntry = Get-Content -LiteralPath (Join-Path $buildRoot 'CMakeCache.txt') | Where-Object { $_ -match '^_?Python3_EXECUTABLE:[^=]+=' } | Select-Object -First 1
    if (-not $pythonEntry) { throw 'Configure a Python3_EXECUTABLE with Python 3.9 or newer and zlib support.' }
    $python = ($pythonEntry -split '=', 2)[1]
    & $python -c 'import sys, zlib; raise SystemExit(0 if sys.version_info >= (3, 9) else 1)'
    if ($LASTEXITCODE -ne 0) { throw 'Export requires Python 3.9 or newer with zlib support.' }
    & $cmake --build $buildRoot --config $configuration --target AsterRuntime AsterSceneTool
    if ($LASTEXITCODE -ne 0) { throw 'Export runtime build failed' }
    $sdk = Join-Path $projectRoot "build/runtime-sdk-$Preset"
    & $cmake --install $buildRoot --config $configuration --prefix $sdk --component AsterRuntime
    if ($LASTEXITCODE -ne 0) { throw 'Runtime SDK installation failed' }
    $outputParent = Split-Path -Parent $outputFile
    [void][System.IO.Directory]::CreateDirectory($outputParent)
    & $python (Join-Path $PSScriptRoot 'ExportGame.py') create --scene-tool (Join-Path $buildRoot 'AsterSceneTool.exe') --runtime-install $sdk --project $projectFile --recipe $recipeFile --output $outputFile
    if ($LASTEXITCODE -ne 0) { throw 'Game export failed' }
} finally {
    $env:PATH = $previousPath
}

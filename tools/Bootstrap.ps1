param()

$ErrorActionPreference = 'Stop'
$toolRoot = Join-Path $PSScriptRoot '..\.tools'
New-Item -ItemType Directory -Force -Path $toolRoot | Out-Null
$packages = @(
    @{
        Name = 'llvm-mingw-20261202-ucrt-x86_64'
        Url = 'https://github.com/mstorsjo/llvm-mingw/releases/download/20261202/llvm-mingw-20261202-ucrt-x86_64.zip'
        Hash = '89853ceeae5863c9e69b13576d0da910b586aff5b250a3a4c2951cd71b497158'
    },
    @{
        Name = 'cmake-4.5.1-windows-x86_64'
        Url = 'https://github.com/Kitware/CMake/releases/download/v4.5.1/cmake-4.5.1-windows-x86_64.zip'
        Hash = 'bfe6eadb245dc8213e0d3feea316b520cb2aae92f5667ffd76059ba6b05c430c'
    },
    @{
        Name = 'ninja'
        Url = 'https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip'
        Hash = '07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65'
    }
)

foreach ($package in $packages) {
    $archive = Join-Path $toolRoot ($package.Name + '.zip')
    if (-not (Test-Path -LiteralPath $archive)) {
        Write-Host "Downloading $($package.Name)"
        Invoke-WebRequest -Uri $package.Url -OutFile $archive
    }
    $actualHash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash
    if ($actualHash -ne $package.Hash) {
        throw "Checksum mismatch for $archive. Remove this archive and retry."
    }
    $destination = $toolRoot
    if ($package.Name -eq 'ninja') {
        $destination = Join-Path $toolRoot 'ninja'
    }
    Write-Host "Extracting $($package.Name)"
    Expand-Archive -LiteralPath $archive -DestinationPath $destination -Force
}
Write-Host 'Workspace tools ready. Run ./tools/Build.ps1.'

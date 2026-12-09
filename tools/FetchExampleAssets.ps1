$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
$destination = Join-Path $repoRoot 'Examples/Assets/StudioSmall09_1k.hdr'
$expectedHash = 'E7CFDA5F4E98E623DB12B8BFD0184E048488E4855D9C83E2751FB44A32E80C45'
if (Test-Path -LiteralPath $destination) {
    if ((Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash -ne $expectedHash) {
        throw 'Existing sample HDRI does not match its pinned hash; it was left unchanged.'
    }
    Write-Host 'Poly Haven example HDRI is already verified.'
    return
}
$temporary = Join-Path (Split-Path -Parent $destination) ('.aster-hdri-' + [guid]::NewGuid().ToString() + '.tmp')
try {
    Invoke-WebRequest -Uri 'https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/1k/studio_small_09_1k.hdr' -OutFile $temporary -TimeoutSec 120
    if ((Get-FileHash -LiteralPath $temporary -Algorithm SHA256).Hash -ne $expectedHash) {
        throw 'Downloaded example HDRI does not match its pinned SHA-256.'
    }
    Move-Item -LiteralPath $temporary -Destination $destination -ErrorAction Stop
} finally {
    if (Test-Path -LiteralPath $temporary) { Remove-Item -LiteralPath $temporary -ErrorAction Stop }
}
Write-Host 'Verified Poly Haven example HDRI.'

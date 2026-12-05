$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$executable = Join-Path $projectRoot 'LayoutFix.exe'
if (-not (Test-Path $executable)) { throw 'Build LayoutFix with BUILD.cmd first.' }
$dist = Join-Path $projectRoot 'dist'
New-Item -ItemType Directory -Path $dist -Force | Out-Null
$archive = Join-Path $dist 'LayoutFix-Win11-x64.zip'
Compress-Archive -Path $executable, (Join-Path $projectRoot 'README.md'), (Join-Path $projectRoot 'THIRD-PARTY-NOTICES.txt') -DestinationPath $archive -Force
$hashes = @($executable, $archive) | ForEach-Object {
    $hash = (Get-FileHash -Algorithm SHA256 -Path $_).Hash.ToLowerInvariant()
    "$hash  $(Split-Path -Leaf $_)"
}
$hashes | Set-Content -Path (Join-Path $dist 'SHA256SUMS.txt') -Encoding ascii

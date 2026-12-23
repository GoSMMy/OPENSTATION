# Build native static Linux aarch64 openstationd for Yandex Station Midi (YNDX-00054 / cucumber).
# Requires one of:
#   - aarch64-linux-musl-gcc / aarch64-linux-musl-g++ (preferred, zero glibc coupling)
#   - aarch64-linux-gnu-gcc  / aarch64-linux-gnu-g++
param(
    [string]$Version = "2.0.26"
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
$DaemonDir = Join-Path $RepoRoot "daemon"
$BuildDir = Join-Path $DaemonDir "build-midi"
$OutDir = Join-Path $RepoRoot "firmware\midi"
$Toolchain = Join-Path $DaemonDir "cmake\toolchain-midi-aarch64.cmake"

$CC = (Get-Command aarch64-linux-musl-gcc, aarch64-linux-gnu-gcc -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if (-not $CC) {
    throw "No Linux aarch64 cross-compiler found (install aarch64-linux-musl-gcc or aarch64-linux-gnu-gcc, or build in WSL/Linux)."
}

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

cmake -S $DaemonDir -B $BuildDir -G Ninja `
    -DCMAKE_TOOLCHAIN_FILE="$Toolchain" `
    -DCMAKE_BUILD_TYPE=Release `
    -DOPENSTATION_PLATFORM_MIDI=ON `
    -DOPENSTATION_BUILD_TESTS=OFF

cmake --build $BuildDir --target openstationd -j 8

$Strip = (Get-Command aarch64-linux-musl-strip, aarch64-linux-gnu-strip -ErrorAction SilentlyContinue | Select-Object -First 1).Source
$BuiltBin = Join-Path $BuildDir "openstationd"
$DestBin = Join-Path $OutDir "openstationd"
if ($Strip) {
    & $Strip -o $DestBin $BuiltBin
} else {
    Copy-Item -Force $BuiltBin $DestBin
}

$Size = (Get-Item $DestBin).Length
$Sha = (Get-FileHash $DestBin -Algorithm SHA256).Hash.ToLower()
$Now = (Get-Date).ToUniversalTime().ToString("yyyy-MM-ddTHH:mm:ssZ")

$Manifest = [ordered]@{
    name = "OpenStation Midi"
    device = "cucumber"
    version = $Version
    autonomous = $true
    changelog = "OpenStation Midi $Version (YNDX-00054 / cucumber / Amlogic A5)"
    buildTimeUtc = $Now
    files = [ordered]@{
        daemon = [ordered]@{
            fileName = "openstationd"
            size = $Size
            sha256 = $Sha
            url = "https://github.com/Olegu621/OPENSTATION/releases/download/v$Version-midi/openstationd"
        }
    }
}
$Manifest | ConvertTo-Json -Depth 5 | Set-Content -Encoding UTF8 (Join-Path $OutDir "manifest.json")
Write-Host "Built OpenStation Midi: $DestBin ($Size bytes, sha256=$Sha)"

# Baixa as dependencias oficiais para third_party/ (SDL2, SDL2_image, SDL2_mixer, ENet, Zig)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$T = Join-Path $Root "third_party"
$D = Join-Path $T "_downloads"
New-Item -ItemType Directory -Force $D | Out-Null
$ProgressPreference = 'SilentlyContinue'
$urls = [ordered]@{
  'SDL2-devel-2.32.10-VC.zip'       = 'https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-VC.zip'
  'SDL2_image-devel-2.8.12-VC.zip'  = 'https://github.com/libsdl-org/SDL_image/releases/download/release-2.8.12/SDL2_image-devel-2.8.12-VC.zip'
  'SDL2_mixer-devel-2.8.2-VC.zip'   = 'https://github.com/libsdl-org/SDL_mixer/releases/download/release-2.8.2/SDL2_mixer-devel-2.8.2-VC.zip'
  'enet-1.3.18.zip'                 = 'https://github.com/lsalzman/enet/archive/refs/tags/v1.3.18.zip'
  'zig-windows-x86_64-0.13.0.zip'   = 'https://ziglang.org/download/0.13.0/zig-windows-x86_64-0.13.0.zip'
}
foreach ($k in $urls.Keys) {
  $out = Join-Path $D $k
  if (-not (Test-Path $out)) { Write-Host "baixando $k"; Invoke-WebRequest $urls[$k] -OutFile $out -UseBasicParsing }
  Expand-Archive $out -DestinationPath $T -Force
}
$zh = (Get-FileHash (Join-Path $D 'zig-windows-x86_64-0.13.0.zip') -Algorithm SHA256).Hash.ToLower()
if ($zh -ne 'd859994725ef9402381e557c60bb57497215682e355204d754ee3df75ee3c158') { throw "hash do Zig nao confere" }
Write-Host "OK: dependencias em $T"

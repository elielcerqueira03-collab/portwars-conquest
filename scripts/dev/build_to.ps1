# Compila o PortWars: Conquest numa pasta de desenvolvimento escolhida (MSVC + CMake + Ninja).
# NAO toca builds\windows (de onde roda o servidor online) - use este script durante o desenvolvimento.
# Uso: powershell -ExecutionPolicy Bypass -File scripts\dev\build_to.ps1 -Out builds\minha_pasta [-NoGame]
param(
    [string]$Out = "builds\dev",
    [string]$Config = "Release",
    [switch]$NoGame,
    [switch]$Clean
)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Build = Join-Path $Root $Out
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "Visual Studio Build Tools (C++) nao encontrado" }
$vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars64.bat"
$cmakeDir = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake"
$cmake = Join-Path $cmakeDir "CMake\bin\cmake.exe"
$ninja = Join-Path $cmakeDir "Ninja\ninja.exe"
$env:VSLANG = "1033"
$rules = Join-Path $Build "CMakeFiles\rules.ninja"
if (-not (Test-Path $rules)) { $rules = Join-Path $Build "rules.ninja" }
if ((Test-Path $rules) -and (Select-String -Path $rules -Pattern "Observa" -Quiet)) { $Clean = $true }
if ($Clean -and (Test-Path $Build)) { Remove-Item -Recurse -Force $Build }
New-Item -ItemType Directory -Force $Build | Out-Null
$game = if ($NoGame) { "OFF" } else { "ON" }
$cmd = "call `"$vcvars`" >nul && `"$cmake`" -S `"$Root`" -B `"$Build`" -G Ninja -DCMAKE_MAKE_PROGRAM=`"$ninja`" -DCMAKE_BUILD_TYPE=$Config -DPW_BUILD_GAME=$game && `"$cmake`" --build `"$Build`" --parallel"
cmd /c $cmd
if ($LASTEXITCODE -ne 0) { throw "falha na compilacao ($LASTEXITCODE)" }
Write-Host "OK: binarios em $Build"

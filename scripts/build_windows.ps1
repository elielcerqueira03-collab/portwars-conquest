# Compila o PortWars: Conquest no Windows (MSVC + CMake + Ninja do Visual Studio Build Tools)
# Uso: powershell -ExecutionPolicy Bypass -File scripts\build_windows.ps1 [-Config Release] [-NoGame] [-Clean]
param(
    [string]$Config = "Release",
    [switch]$NoGame,
    [switch]$Clean
)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Build = Join-Path $Root "builds\windows"
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "Visual Studio Build Tools (C++) nao encontrado" }
$vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars64.bat"
$cmakeDir = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake"
$cmake = Join-Path $cmakeDir "CMake\bin\cmake.exe"
$ninja = Join-Path $cmakeDir "Ninja\ninja.exe"
if ($Clean -and (Test-Path $Build)) { Remove-Item -Recurse -Force $Build }
New-Item -ItemType Directory -Force $Build | Out-Null
$game = if ($NoGame) { "OFF" } else { "ON" }
$cmd = "call `"$vcvars`" >nul && `"$cmake`" -S `"$Root`" -B `"$Build`" -G Ninja -DCMAKE_MAKE_PROGRAM=`"$ninja`" -DCMAKE_BUILD_TYPE=$Config -DPW_BUILD_GAME=$game && `"$cmake`" --build `"$Build`" --parallel"
cmd /c $cmd
if ($LASTEXITCODE -ne 0) { throw "falha na compilacao ($LASTEXITCODE)" }
Write-Host "OK: binarios em $Build"

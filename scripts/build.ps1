# Configura, compila (Win32) e roda os testes C++ do PickUp Express HD.
param([string]$Config = "Release")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw "vswhere não encontrado: instale o Visual Studio 2022 Build Tools (ver README)" }
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "Build Tools sem o compilador C++ x86/x64" }
$bin = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
$cmake = Join-Path $bin "cmake.exe"
$ctest = Join-Path $bin "ctest.exe"
if (-not (Test-Path $cmake)) { throw "CMake do Visual Studio não encontrado em $bin (componente 'C++ CMake tools for Windows')" }
$build = Join-Path $root "build"

& $cmake -S (Join-Path $root "dll") -B $build -G "Visual Studio 17 2022" -A Win32
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $cmake --build $build --config $Config
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $ctest --test-dir $build -C $Config --output-on-failure --no-tests=ignore
exit $LASTEXITCODE

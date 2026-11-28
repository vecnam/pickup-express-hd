# Gera o pacote de release: "Instalar PickUp Express HD.exe" (PyInstaller, com as DLLs dentro) e o zip para o GitHub.
# Antes: scripts/build.ps1 (d3d8.dll) e o build do tools/netlog (wsock32.dll). Precisa de: pip install pyinstaller
param([string]$Version = "1.0.0")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$d3d8 = Join-Path $root "build\Release\d3d8.dll"
$wsock = Join-Path $root "build-netlog\Release\wsock32.dll"
foreach ($f in @($d3d8, $wsock)) { if (-not (Test-Path $f)) { throw "falta $f (compile antes)" } }

$work = Join-Path $root "build-release"
if (Test-Path $work) { Remove-Item -Recurse -Force $work }
New-Item -ItemType Directory -Force $work | Out-Null

$name = "Instalar PickUp Express HD"
& python -m PyInstaller --noconfirm --onefile --console --name $name `
    --distpath (Join-Path $work "dist") --workpath (Join-Path $work "pyi") --specpath $work `
    --paths $root `
    --add-data "$d3d8;payload" --add-data "$wsock;payload" `
    (Join-Path $root "tools\installer.py")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$pkg = Join-Path $work "PickUp-Express-HD-v$Version"
New-Item -ItemType Directory -Force $pkg | Out-Null
Copy-Item (Join-Path $work "dist\$name.exe") $pkg
Copy-Item (Join-Path $root "docs\LEIA-ME.txt") $pkg
Copy-Item (Join-Path $root "LICENSE") (Join-Path $pkg "LICENSE.txt")
Copy-Item (Join-Path $root "third_party\d3d8to9\LICENSE.md") (Join-Path $pkg "LICENSE-d3d8to9.txt")

$zip = Join-Path $work "PickUp-Express-HD-v$Version.zip"
Compress-Archive -Path (Join-Path $pkg "*") -DestinationPath $zip -Force
Get-Item $zip | Select-Object FullName, Length

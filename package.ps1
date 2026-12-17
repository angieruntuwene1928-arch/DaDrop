$ErrorActionPreference = "Stop"

$Qt    = "C:\Qt\6.12.1\mingw_64"
$Tools = "C:\Qt\Tools"
$env:PATH = "$Tools\mingw1510_64\bin;$Tools\CMake_64\bin;$Tools\Ninja;$Qt\bin;" + $env:PATH

Set-Location $PSScriptRoot

cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DDADROP_NO_CONSOLE=ON "-DCMAKE_PREFIX_PATH=$Qt"
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
cmake --build build-release
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

$dist = Join-Path $PSScriptRoot "dist\DaDrop"
Remove-Item -Recurse -Force $dist -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Path $dist | Out-Null

Copy-Item "build-release\DaDrop.exe" $dist
& "$Qt\bin\windeployqt.exe" --release --no-translations "$dist\DaDrop.exe"
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }

$zip = Join-Path $PSScriptRoot "dist\DaDrop-portable.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path (Join-Path $dist '*') -DestinationPath $zip -Force

Write-Host ""
Write-Host "Done. Share this file: $zip"
Write-Host "Anyone can unzip it and double-click DaDrop.exe."

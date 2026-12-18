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
& "$Qt\bin\windeployqt.exe" --release --no-translations --compiler-runtime "$dist\DaDrop.exe"
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }

$requiredDlls = @("Qt6Multimedia.dll", "Qt6MultimediaWidgets.dll")
foreach ($dll in $requiredDlls) {
    if (-not (Test-Path (Join-Path $dist $dll))) {
        throw "The portable package is missing $dll. Check the Qt deployment output."
    }
}

$portableReadme = @"
Da Drop - Portable Edition
==========================

Quick start:
1. Extract the entire ZIP to a folder.
2. Keep all files together; do not run DaDrop.exe from inside the ZIP or move it by itself.
3. Double-click DaDrop.exe to start the app. No terminal, PowerShell, installation, or Qt setup is needed.
4. Allow the app through Windows Firewall on private networks when prompted.
5. Connect your phone to the same Wi-Fi or hotspot and scan the QR code.

Files received from your phone are saved in Downloads\DaDrop.
"@
Set-Content -Path (Join-Path $dist "README-PORTABLE.txt") -Value $portableReadme -Encoding UTF8

$zip = Join-Path $PSScriptRoot "dist\DaDrop-portable.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path (Join-Path $dist '*') -DestinationPath $zip -Force

if ((Get-Item $zip).Length -le 0) { throw "The portable ZIP was not created correctly." }

Write-Host ""
Write-Host "Done. Share this file: $zip"
Write-Host "Extract the complete ZIP folder, then double-click DaDrop.exe."

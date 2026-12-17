# 大Drop

(大) Da means big in chinese so its actually mean big drop ^^ but anyway this is a
Offline text and file transfer between a Windows laptop and a phone, over the
local Wi-Fi or a phone hotspot. No internet, no accounts, no phone app: the
phone uses its normal browser feel free to use or to try :D if there's anything i should change lmk

## How it works? :O
1. The laptop app runs a small web server (Qt `QTcpServer`) and shows a QR code.
2. The phone scans the QR code (or opens `http://dadrop.local`) and gets the page.
3. Phone -> laptop: files and text are streamed to `Downloads\DaDrop`.
4. Laptop -> phone: files are shared straight from where they are on disk, with
   preview (images, video, audio, PDF) and download.

## Folders
- `src/server`  HTTP server and the phone web page
- `src/util`    network address, QR code, `dadrop.local` name, file icons
- `src/mainwindow.*` laptop window
- `assets`      art used by the window and the phone page (built into the exe)

## Build (VS Code terminal, Qt 6.12.1 MinGW)
```
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/mingw_64
cmake --build build
.\build\DaDrop.exe
```

## Make a version anyone can run (no VS Code needed)
```
powershell -ExecutionPolicy Bypass -File .\package.ps1
```
This creates `dist\DaDrop-portable.zip`. Unzip it anywhere and double-click
`DaDrop.exe`. Allow it in the Windows Firewall when asked (Private networks).

## Third-party
Qt 6 (Widgets, Network), Nayuki QR Code generator (MIT), SQLite via Qt Sql (planned).

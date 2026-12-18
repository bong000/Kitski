param([switch]$ToolsOnly)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
New-Item -Path release -ItemType Directory -Force | Out-Null
Copy-Item vendor\native\pdfium.dll,vendor\native\resvg.exe,README.md -Destination release
Copy-Item vendor\licenses -Destination release -Recurse -Force
New-Item -Path release\ocr -ItemType Directory -Force | Out-Null
Copy-Item vendor\ocr\*.dll,vendor\ocr\*.onnx,vendor\ocr\*.txt -Destination release\ocr
g++ -std=c++17 -O2 -s -municode -static -o release\Oryn.OCR.exe OCR.cpp -isystem vendor/ocr
if($LASTEXITCODE){exit $LASTEXITCODE}
g++ -std=c++17 -O2 -s -municode -static -o release\Oryn.Translate.exe Translate.cpp -isystem vendor/ocr -lpsapi
if($LASTEXITCODE){exit $LASTEXITCODE}
windres Orbit.rc -O coff -o release\Oryn.res.o
if($LASTEXITCODE){exit $LASTEXITCODE}
$qrObjects = foreach($part in 'quirc','identify','decode','version_db'){
    $obj="release\$part.o"
    gcc -std=c11 -O2 -c "vendor\qr\$part.c" -o $obj
    if($LASTEXITCODE){exit $LASTEXITCODE}
    $obj
}
g++ -std=c++17 -Os -s -mwindows -static -o release\Oryn.UI.exe Tools.cpp vendor\qr\qrcodegen.cpp @qrObjects release\Oryn.res.o -lruntimeobject -lcrypt32 -ldwrite -ld2d1 -lgdiplus -lmfplay -lmfplat -lmfuuid -lwindowscodecs -lbcrypt -lcomctl32 -lcomdlg32 -ldwmapi -lole32 -loleaut32 -luuid -lshlwapi -lshell32 -lgdi32 -luser32
if($LASTEXITCODE -or $ToolsOnly){exit $LASTEXITCODE}
g++ -std=c++17 -Os -s -mwindows -static -o release\Oryn.exe Orbit.cpp release\Oryn.res.o -lwinmm -lcrypt32 -lwindowscodecs -ld2d1 -ldwrite -lcomdlg32 -lruntimeobject -ldwmapi -lole32 -loleaut32 -luuid -lshlwapi -lshell32 -lgdi32 -luser32 -ladvapi32 -lpsapi
exit $LASTEXITCODE

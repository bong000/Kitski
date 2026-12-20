param([switch]$ToolsOnly,[switch]$Warnings)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
& .\scripts\Check-Dependencies.ps1
$warningFlags = @()
if ($Warnings) {$warningFlags = '-Wall','-Wextra','-Wno-missing-field-initializers','-Wno-cast-function-type'}
New-Item -Path release -ItemType Directory -Force | Out-Null
Copy-Item vendor\native\pdfium.dll,vendor\native\resvg.exe -Destination release
# Preserve the offline manual's relative links.
& .\scripts\Copy-Manual.ps1 -Destination release
Copy-Item vendor\licenses -Destination release -Recurse -Force
New-Item -Path release\ocr -ItemType Directory -Force | Out-Null
& .\scripts\Copy-Models.ps1 -Destination release\ocr -IncludeArabic
$legacy=Join-Path $PSScriptRoot 'release\ocr\u2netp.onnx'
if((Test-Path -LiteralPath $legacy -PathType Leaf) -and (Get-FileHash -LiteralPath $legacy).Hash -eq '309c8469258dda742793dce0ebea8e6dd393174f89934733ecc8b14c76f4ddd8'){
    Remove-Item -LiteralPath $legacy
}
g++ @warningFlags -std=c++17 -O2 -s -municode -static -o release\Oryn.OCR.exe src/OCR.cpp -isystem vendor/ocr
if($LASTEXITCODE){exit $LASTEXITCODE}
g++ @warningFlags -std=c++17 -O2 -s -municode -static -o release\Oryn.Translate.exe src/Translate.cpp -isystem vendor/ocr -lpsapi
if($LASTEXITCODE){exit $LASTEXITCODE}
windres assets/Oryn.rc -O coff -o release\Oryn.res.o
if($LASTEXITCODE){exit $LASTEXITCODE}
$qrObjects = foreach($part in 'quirc','identify','decode','version_db'){
    $obj="release\$part.o"
    gcc -std=c11 -O2 -c "vendor\qr\$part.c" -o $obj
    if($LASTEXITCODE){exit $LASTEXITCODE}
    $obj
}
g++ @warningFlags -std=c++17 -Os -s -mwindows -static -o release\Oryn.UI.exe src/Tools.cpp vendor\qr\qrcodegen.cpp @qrObjects release\Oryn.res.o -lruntimeobject -lcrypt32 -ldwrite -ld2d1 -lgdiplus -lmfplay -lmfplat -lmfuuid -lwindowscodecs -lbcrypt -lcomctl32 -lcomdlg32 -ldwmapi -lole32 -loleaut32 -luuid -lshlwapi -lshell32 -lgdi32 -luser32
if($LASTEXITCODE -or $ToolsOnly){exit $LASTEXITCODE}
g++ @warningFlags -std=c++17 -Os -s -mwindows -static -o release\Oryn.exe src/Orbit.cpp release\Oryn.res.o -lwinmm -lcrypt32 -lwindowscodecs -ld2d1 -ldwrite -lcomdlg32 -lruntimeobject -ldwmapi -lole32 -loleaut32 -luuid -lshlwapi -lshell32 -lgdi32 -luser32 -ladvapi32 -lpsapi
exit $LASTEXITCODE

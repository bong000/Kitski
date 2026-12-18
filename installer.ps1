$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$libs='-ldwrite','-ld2d1','-lgdiplus','-lbcrypt','-lcomctl32','-lcomdlg32','-ldwmapi','-lole32','-loleaut32','-luuid','-lshlwapi','-lshell32','-lgdi32','-luser32','-ladvapi32'
g++ -std=c++17 -Os -c src/Setup.cpp -o release\Setup.o
if($LASTEXITCODE){exit $LASTEXITCODE}
g++ -static -s -mwindows release\Setup.o release\Oryn.res.o -o release\Oryn.Packs.exe @libs
if($LASTEXITCODE){exit $LASTEXITCODE}
New-Item -ItemType Directory -Path checks -Force | Out-Null
$stage=New-Item -Type Directory -Path ("checks\payload-"+[Guid]::NewGuid())
try {
New-Item -Type Directory -Path "$stage\ocr" |Out-Null
Copy-Item release\Oryn.exe,release\Oryn.UI.exe,release\Oryn.OCR.exe,release\Oryn.Translate.exe,release\Oryn.Packs.exe,release\pdfium.dll,release\resvg.exe,README.md,vendor\licenses -Destination $stage -Recurse
Copy-Item vendor\ocr\*.txt,vendor\ocr\u2netp.onnx,vendor\ocr\onnxruntime.dll,vendor\ocr\en_pp-ocrv5_mobile_rec.onnx,vendor\ocr\pp-ocrv5_mobile_det.onnx -Destination "$stage\ocr"
Compress-Archive -Path "$stage\*" -DestinationPath release\core.zip -Force
 } finally {
    $root = (Resolve-Path -LiteralPath '.\checks').Path
    $folder = (Resolve-Path -LiteralPath $stage.FullName).Path
    if ([IO.Path]::GetDirectoryName($folder) -eq $root -and [IO.Path]::GetFileName($folder) -match '^payload-[0-9a-f-]{36}$') {
        Remove-Item -LiteralPath $folder -Recurse -Force
    }
}
'301 RCDATA "release/core.zip"' | Set-Content release\Payload.rc -Encoding ascii
windres release\Payload.rc -O coff -o release\Payload.res.o
if($LASTEXITCODE){exit $LASTEXITCODE}
g++ -static -s -mwindows release\Setup.o release\Oryn.res.o release\Payload.res.o -o Oryn-Setup.exe @libs
if($LASTEXITCODE){exit $LASTEXITCODE}
Get-Item Oryn-Setup.exe | Select-Object Name,Length

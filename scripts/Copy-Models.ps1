param([Parameter(Mandatory)][string]$Destination, [switch]$IncludeArabic)
$ErrorActionPreference='Stop'
# Only ship runtime assets. Experiments and training inputs stay out of setup.
$files=@(
    'onnxruntime.dll','cutout-detail.onnx','cutout-select.onnx','cutout12.onnx',
    'en_pp-ocrv5_mobile_rec.onnx','pp-ocrv5_mobile_det.onnx',
    'arabic.txt','cyrillic.txt','devanagari.txt','el.txt','en.txt','korean.txt','latin.txt'
)
if($IncludeArabic){$files+='arabic_pp-ocrv5_mobile_rec.onnx'}
foreach($file in $files){
    Copy-Item -LiteralPath (Join-Path "$PSScriptRoot\..\vendor\ocr" $file) -Destination $Destination -Force
}

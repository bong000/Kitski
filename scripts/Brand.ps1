# Render directly from the approved vectors. Windows supports PNG icon entries.
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
& "$PSScriptRoot\Check-Dependencies.ps1"
$renderer=Join-Path $root 'vendor\native\resvg.exe'
& $renderer --skip-system-fonts --width 256 "$root/assets/Oryn.svg" "$root/assets/kitski.png"
if($LASTEXITCODE){throw "Installer logo render failed"}
# Keep the gradients and clip path in the original coordinate space.
[xml]$art=Get-Content -LiteralPath "$root/assets/Oryn.svg" -Raw
$svg=$art.DocumentElement
$parts=@($svg.SelectNodes("./*[local-name()='g' or local-name()='path']"))
if($parts.Count -ne 3){throw "Expected Kitski's coat, rear ear and face"}
$svg.SetAttribute('viewBox','0 0 768 256')
$svg.SetAttribute('width','768')
for($i=1;$i -lt 3;$i++){$parts[$i].SetAttribute('transform',"translate($($i*256) 0)")}
$strip=[IO.Path]::GetTempFileName()
try {
    $art.Save($strip)
    & $renderer --skip-system-fonts "$strip" "$root/assets/kitski-parts.png"
    if($LASTEXITCODE){throw "Fox animation render failed"}
} finally {[IO.File]::Delete($strip)}
$images=[ordered]@{}
$temp=[IO.Path]::GetTempFileName()
try {
    foreach($size in 16,20,24,32,40,48,64,96,128,256){
        $asset=if($size -lt 32){'Symbol.svg'}else{'Oryn.svg'}
        & $renderer --skip-system-fonts --width $size "$root\assets\$asset" $temp
        if($LASTEXITCODE){throw "Render failed for $asset at $size px"}
        $images.Add($size,[IO.File]::ReadAllBytes($temp))
    }
} finally {[IO.File]::Delete($temp)}
$buffer=[IO.MemoryStream]::new()
$writer=[IO.BinaryWriter]::new($buffer)
try {
    $writer.Write([uint16]0)
    $writer.Write([uint16]1)
    $writer.Write([uint16]$images.Count)
    $offset=6+16*$images.Count
    foreach($entry in $images.GetEnumerator()){
        $side=[byte]($entry.Key % 256)
        $writer.Write($side)
        $writer.Write($side)
        $writer.Write([uint16]0)
        $writer.Write([uint16]1)
        $writer.Write([uint16]32)
        $writer.Write([uint32]$entry.Value.Length)
        $writer.Write([uint32]$offset)
        $offset+=$entry.Value.Length
    }
    foreach($entry in $images.GetEnumerator()){$writer.Write([byte[]]$entry.Value)}
    $writer.Flush()
    [IO.File]::WriteAllBytes("$root\assets\Oryn.ico",$buffer.ToArray())
} finally {$writer.Dispose();$buffer.Dispose()}

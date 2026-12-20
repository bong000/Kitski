param([switch]$BuildOnly,[switch]$SkipCompile,[switch]$IncludeDesktop,[switch]$Benchmark)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
& .\tests\CheckManual.ps1
New-Item -ItemType Directory -Path checks -Force |Out-Null
function Assert-CompilerSuccess {if ($LASTEXITCODE) {throw "Compilation failed: $LASTEXITCODE"}}
if(!$SkipCompile){
    if(!(Test-Path 'release\Oryn.res.o') -or !(Test-Path 'release\quirc.o')){
        & .\build.ps1
        Assert-CompilerSuccess
    }
    $qrObjects='release\quirc.o','release\identify.o','release\decode.o','release\version_db.o'
    Copy-Item release\pdfium.dll checks -Force
    g++ -Isrc -Itests -DORYN_ENABLE_TESTS -std=c++17 -Os -s -mwindows -static -o checks\Oryn.TestUI.exe src/Tools.cpp vendor\qr\qrcodegen.cpp @qrObjects release\Oryn.res.o -lruntimeobject -lcrypt32 -ldwrite -ld2d1 -lgdiplus -lmfplay -lmfplat -lmfuuid -lwindowscodecs -lbcrypt -lcomctl32 -lcomdlg32 -ldwmapi -lole32 -loleaut32 -luuid -lshlwapi -lshell32 -lgdi32 -luser32
    Assert-CompilerSuccess
    g++ -Isrc -Itests -DORYN_ENABLE_TESTS -std=c++17 -Os -s  -static -o checks\StudioTest.exe tests/StudioTest.cpp vendor\qr\qrcodegen.cpp @qrObjects release\Oryn.res.o -lruntimeobject -lcrypt32 -ldwrite -ld2d1 -lgdiplus -lmfplay -lmfplat -lmfuuid -lwindowscodecs -lbcrypt -lcomctl32 -lcomdlg32 -ldwmapi -lole32 -loleaut32 -luuid -lshlwapi -lshell32 -lgdi32 -luser32
    Assert-CompilerSuccess
    $suite='CalculatorTest','QuickCheck','StorageTest','VoiceTest','HistoryTest','MenuCheck','HomeTest','Soak'
    if($IncludeDesktop){$suite+='DesktopSelectionTest'}
    if($Benchmark){$suite+='RenderBench'}
    foreach($name in $suite){
        $entry=@()
        if($name -eq 'HomeTest'){$entry+='-municode'}
        g++ @entry -std=c++17 -Os -s  -static -o "checks\$name.exe" -Isrc -Itests -DORYN_ENABLE_TESTS "tests/$name.cpp" release\Oryn.res.o -lwinmm -lcrypt32 -lwindowscodecs -ld2d1 -ldwrite -lcomdlg32 -lruntimeobject -ldwmapi -lole32 -loleaut32 -luuid -lshlwapi -lshell32 -lgdi32 -luser32 -ladvapi32 -lpsapi
        Assert-CompilerSuccess
    }
}
if($BuildOnly){exit 0}
function Invoke-OrynProbe([string]$Name,[string[]]$Options=@()){
 $arguments=@{FilePath=(Join-Path $PWD "checks\$Name.exe");WindowStyle="Hidden";RedirectStandardOutput=(Join-Path $PWD "checks\$Name.out");RedirectStandardError=(Join-Path $PWD "checks\$Name.err");Wait=$true;PassThru=$true}
 if($Options.Count){$arguments.ArgumentList=$Options}
 $p=Start-Process @arguments
 Write-Output "$Name exit $($p.ExitCode)"
 Get-Content $arguments.RedirectStandardOutput
 Get-Content $arguments.RedirectStandardError
 if($p.ExitCode -ne 0){throw "Failed: $Name"}
}
Add-Type -AssemblyName System.Speech
$voice=New-Object System.Speech.Synthesis.SpeechSynthesizer
$fmt=New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(16000,[System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen,[System.Speech.AudioFormat.AudioChannel]::Mono)
try{$voice.SetOutputToWaveFile((Join-Path $PWD 'checks\fixture.wav'), $fmt);$voice.Speak("The camera is on the table. Please pick up the camera.")}finally{$voice.Dispose()}
$path=Join-Path $PWD 'checks\fixture.wav'
[byte[]]$wav=[IO.File]::ReadAllBytes($path)
if($wav[16] -eq 18){$wav[16]=16; [byte[]]$wav=$wav[0..35]+$wav[38..($wav.Length-1)]; [BitConverter]::GetBytes([int]($wav.Length-8)).CopyTo($wav,4);[IO.File]::WriteAllBytes($path,$wav)}
Add-Type -AssemblyName System.IO.Compression
foreach($kind in 'hyperlink','image'){
    $stream=[IO.File]::Create((Join-Path $PWD "checks\$kind.docx"))
    $zip=[IO.Compression.ZipArchive]::new($stream,[IO.Compression.ZipArchiveMode]::Create)
    $parts=@{
        '[Content_Types].xml'='<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/></Types>'
        'word/document.xml'='<document/>'
        'word/_rels/document.xml.rels'='<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/'+$kind+'" Target="https://example.invalid/test" TargetMode="External"/></Relationships>'
    }
    try{foreach($entry in $parts.Keys){
        $writer=[IO.StreamWriter]::new($zip.CreateEntry($entry).Open())
        try{$writer.Write($parts[$entry])}finally{$writer.Dispose()}
    }}finally{$zip.Dispose();$stream.Dispose()}
}
Invoke-OrynProbe CalculatorTest
Invoke-OrynProbe MenuCheck
Invoke-OrynProbe QuickCheck
Invoke-OrynProbe StorageTest
Invoke-OrynProbe StorageTest @('--changes')
Invoke-OrynProbe StudioTest
Invoke-OrynProbe Oryn.TestUI @('--shelf-check')
Invoke-OrynProbe VoiceTest
Invoke-OrynProbe Soak
Invoke-OrynProbe HistoryTest
$key='Software\OrbitHomeTest-'+[Guid]::NewGuid().ToString()
$hive=[Microsoft.Win32.Registry]::CurrentUser
$hive.CreateSubKey($key).Dispose()
try {Invoke-OrynProbe HomeTest @($key,'write');Invoke-OrynProbe HomeTest @($key,'read')} finally {$hive.DeleteSubKeyTree($key)}
if($IncludeDesktop){Invoke-OrynProbe DesktopSelectionTest}
if($Benchmark){Invoke-OrynProbe RenderBench}

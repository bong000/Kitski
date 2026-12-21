param([ValidatePattern('^[a-fA-F0-9]{40}$')][string]$SigningThumbprint,
      [string]$TimestampServer='http://timestamp.digicert.com',[switch]$TestInstall,[switch]$WithAcceleration)
$ErrorActionPreference='Stop'
function Set-OrynSignature([string]$Path){
    if(!$SigningThumbprint){return}
    $cert=Get-ChildItem Cert:\CurrentUser\My,Cert:\LocalMachine\My -CodeSigningCert |
        Where-Object {$_.Thumbprint -eq $SigningThumbprint -and $_.HasPrivateKey} |Select-Object -First 1
    if(!$cert){throw 'Signing certificate with private key not found.'}
    $sig=Set-AuthenticodeSignature -FilePath $Path -Certificate $cert -HashAlgorithm SHA256 -TimestampServer $TimestampServer
    $verified=Get-AuthenticodeSignature -FilePath $Path
    if($sig.Status -ne 'Valid' -or $verified.Status -ne 'Valid' -or !$verified.TimeStamperCertificate -or
       $verified.SignerCertificate.Thumbprint -ne $SigningThumbprint){throw "Invalid or untimestamped signature on $Path"}
}
Set-Location $PSScriptRoot
& .\scripts\Check-Dependencies.ps1 -CheckStaging
$libs='-ldwrite','-ld2d1','-lgdiplus','-lbcrypt','-lcomctl32','-lcomdlg32','-ldwmapi','-lole32','-loleaut32','-luuid','-lshlwapi','-lshell32','-lgdi32','-luser32','-ladvapi32'
g++ -std=c++17 -Os -c src/Setup.cpp -o release\Setup.o
if($LASTEXITCODE){exit $LASTEXITCODE}
g++ -static -s -mwindows release\Setup.o release\Oryn.res.o -o release\Oryn.Packs.exe @libs
if($LASTEXITCODE){exit $LASTEXITCODE}
New-Item -ItemType Directory -Path checks -Force | Out-Null
foreach($binary in 'Oryn.exe','Oryn.UI.exe','Oryn.OCR.exe','Oryn.Translate.exe','Oryn.Packs.exe'){
    Set-OrynSignature "release\$binary"
}
$stage=New-Item -Type Directory -Path ("checks\payload-"+[Guid]::NewGuid())
try {
New-Item -Type Directory -Path "$stage\ocr" |Out-Null
Copy-Item release\Oryn.exe,release\Oryn.UI.exe,release\Oryn.OCR.exe,release\Oryn.Translate.exe,release\Oryn.Packs.exe,release\pdfium.dll,release\resvg.exe,vendor\licenses -Destination $stage -Recurse
& .\scripts\Copy-Manual.ps1 -Destination $stage.FullName
& .\scripts\Copy-Models.ps1 -Destination "$stage\ocr"
if($WithAcceleration){
    New-Item -ItemType Directory -Path "$stage\accel" | Out-Null
    foreach($name in 'onnxruntime.dll','whisper-vulkan.exe','LICENSE','ThirdPartyNotices.txt','Whisper-LICENSE.txt'){
        Copy-Item -LiteralPath (Join-Path 'release\accel' $name) -Destination "$stage\accel"
    }
    & .\scripts\Check-Dependencies.ps1 -AccelerationPath "$stage\accel"
}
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
Set-OrynSignature '.\Oryn-Setup.exe'
if($TestInstall){
    g++ -Isrc -std=c++17 -Os -static -s tests/InstallTest.cpp release\Oryn.res.o release\Payload.res.o -o checks\InstallTest.exe @libs
    if($LASTEXITCODE){exit $LASTEXITCODE}
    $test=Start-Process .\checks\InstallTest.exe -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput checks\install.out -RedirectStandardError checks\install.err
    Get-Content checks\install.out,checks\install.err
    if($test.ExitCode){throw "Install test failed: $($test.ExitCode)"}
}
Get-Item Oryn-Setup.exe | Select-Object Name,Length

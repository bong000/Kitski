# Offline check. Do not regenerate the lock as part of a build.
param([switch]$CheckStaging,[string]$AccelerationPath)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$vendor=Join-Path $root 'vendor'
$expected=@{}
foreach($row in Get-Content -LiteralPath "$vendor\dependencies.sha256"){
    if($row -cnotmatch '^([a-f0-9]{64})  (.+)$'){throw "Malformed dependency lock entry: $row"}
    $expected.Add($Matches[2],$Matches[1])
}
function Get-OrynDependencyHash([string]$file){
    if($file -match '\.(dll|exe|onnx)$'){return (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash}
    # Normalize Git line endings. Latin-1 round-trips every other byte.
    $encoding=[Text.Encoding]::GetEncoding(28591)
    $content=$encoding.GetString([IO.File]::ReadAllBytes($file)).Replace("`r`n","`n")
    $sha=[Security.Cryptography.SHA256]::Create()
    try{return [BitConverter]::ToString($sha.ComputeHash($encoding.GetBytes($content))).Replace('-','')}
    finally{$sha.Dispose()}
}
$files=@(Get-ChildItem $vendor -File -Recurse -Force) + @(Get-Item "$root\src\Catalog.hpp")
foreach($file in $files){
    $path=$file.FullName.Substring($root.Length+1).Replace('\','/')
    if($path -in 'vendor/README.md','vendor/dependencies.sha256'){continue}
    if(!$expected.ContainsKey($path) -or (Get-OrynDependencyHash $file.FullName) -ne $expected[$path]){
        throw "Review new or changed dependency: $path"
    }
    if($CheckStaging -and $path -match '^vendor/native/(.+)$'){
        $copy=Join-Path "$root\release" $Matches[1]
        if((Get-OrynDependencyHash $copy) -ne $expected[$path]){throw "Rebuild stale dependency: $path"}
    }
    if($CheckStaging -and $path -eq 'vendor/ocr/onnxruntime.dll' -and
       (Get-OrynDependencyHash "$root\release\ocr\onnxruntime.dll") -ne $expected[$path]){
        throw 'Rebuild the shared ONNX runtime.'
    }
    $expected.Remove($path)
}
if($expected.Count){throw "Missing dependencies: $($expected.Keys -join ', ')"}
foreach($row in Get-Content -LiteralPath "$PSScriptRoot\acceleration.sha256"){
    if($row -cnotmatch '^([a-f0-9]{64})  ([a-zA-Z0-9.-]+)$'){throw "Malformed accelerator lock entry: $row"}
    $expected.Add($Matches[2],$Matches[1])
}
$required='whisper-vulkan.exe','Whisper-LICENSE.txt'
if(Compare-Object $required @($expected.Keys)){throw 'Unexpected accelerator lock inventory.'}
if($AccelerationPath -or ($CheckStaging -and (Test-Path "$root\release\accel"))){
    if(!$AccelerationPath){$AccelerationPath="$root\release\accel"}
    foreach($file in Get-ChildItem -LiteralPath $AccelerationPath -Force){
        if($file.PSIsContainer -or !$expected.ContainsKey($file.Name) -or
           (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash -ne $expected[$file.Name]){
            throw "Review unexpected or changed accelerator: $($file.Name)"
        }
        $expected.Remove($file.Name)
    }
    if($expected.Count){
        throw "Missing accelerator files: $($expected.Keys -join ', ')"
    }
}
Write-Output 'Dependency integrity check passed.'

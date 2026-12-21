# Build the optional x64 helpers. Requires MinGW-w64, Ninja, CMake,
# and a Vulkan SDK with glslc and SPIRV-Headers.
param([string]$Sdk=$env:VULKAN_SDK)
$ErrorActionPreference='Stop'
if(!$Sdk){throw 'Set VULKAN_SDK or pass -Sdk.'}
$root=Split-Path $PSScriptRoot -Parent
$cache=Join-Path $root 'checks\accelerator-build'
$out=Join-Path $root 'release\accel'
New-Item -ItemType Directory -Path $cache,$out -Force | Out-Null
function Get-PinnedArchive($name,$url,$hash){
    $path=Join-Path $cache $name
    if(!(Test-Path -LiteralPath $path)){Invoke-WebRequest -Uri $url -OutFile $path}
    if((Get-FileHash -LiteralPath $path).Hash -ne $hash){throw "Unexpected contents: $name"}
    return $path
}
function Invoke-CheckedBuild($program,[string[]]$options){
    & $program @options
    if($LASTEXITCODE){throw "$program failed with exit code $LASTEXITCODE"}
}
$ort=Get-PinnedArchive 'ort.zip' 'https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime.directml/1.24.4/microsoft.ml.onnxruntime.directml.1.24.4.nupkg' '57E9F11B73437BEF7A309496135D4C1F96B1A8E9DDBA60013FA27BFC1D788681'
$whisper=Get-PinnedArchive 'whisper.zip' 'https://codeload.github.com/ggml-org/whisper.cpp/zip/refs/tags/b5907' 'C4ADA18A578EF5E40B71737088182E0BAE6249B46FC84E4634D1A582D7A687C3'
Invoke-CheckedBuild tar.exe @('-xf',$ort,'-C',$cache,'runtimes/win-x64/native/onnxruntime.dll','LICENSE','ThirdPartyNotices.txt')
Invoke-CheckedBuild tar.exe @('-xf',$whisper,'-C',$cache)
$src=Join-Path $cache 'whisper.cpp-b5907'
$build=Join-Path $cache 'build'
# Older MinGW headers lack the optional Windows thread power hint.
$cpu=Join-Path $src 'ggml\src\ggml-cpu\ggml-cpu.c'
$code=(Get-Content $cpu -Raw) -replace '(?m)#if _WIN32_WINNT >= 0x0602(?=\s+THREAD_POWER_THROTTLING_STATE)','#if _WIN32_WINNT >= 0x0602 && defined(THREAD_POWER_THROTTLING_CURRENT_VERSION)'
[IO.File]::WriteAllText($cpu,$code)
$vk=Join-Path $src 'ggml\src\ggml-vulkan\ggml-vulkan.cpp'
[IO.File]::WriteAllText($vk,"#include <spirv/unified1/spirv.hpp>"+[Environment]::NewLine+(Get-Content $vk -Raw))
$priorSdk=$env:VULKAN_SDK
$priorHeaders=$env:CPLUS_INCLUDE_PATH
try {
    $env:VULKAN_SDK=$Sdk
    $env:CPLUS_INCLUDE_PATH=Join-Path $Sdk 'Include'
    Invoke-CheckedBuild cmake @('-G','Ninja','-S',$src,'-B',$build,'-DGGML_VULKAN=ON','-DGGML_NATIVE=OFF',
        '-DGGML_OPENMP=OFF','-DGGML_CCACHE=OFF','-DBUILD_SHARED_LIBS=OFF','-DWHISPER_BUILD_TESTS=OFF',
        '-DWHISPER_CURL=OFF','-DCMAKE_BUILD_TYPE=Release','-DCMAKE_EXE_LINKER_FLAGS=-static -static-libstdc++ -static-libgcc')
    Invoke-CheckedBuild cmake @('--build',$build,'--target','whisper-cli','-j','3')
    Invoke-CheckedBuild strip @('-s',"$build\bin\whisper-cli.exe",'-o',"$out\whisper-vulkan.exe")
} finally {
    $env:VULKAN_SDK=$priorSdk
    $env:CPLUS_INCLUDE_PATH=$priorHeaders
}
Copy-Item "$cache\runtimes\win-x64\native\onnxruntime.dll","$cache\LICENSE","$cache\ThirdPartyNotices.txt" -Destination $out
Copy-Item "$src\LICENSE" -Destination "$out\Whisper-LICENSE.txt"

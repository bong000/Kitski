[CmdletBinding()]
param(
    [ValidateSet('native','older','budget','potato')]
    [string[]]$Profile = @('native','older','budget','potato'),
    [switch]$Quick,
    [switch]$Tools,
    [switch]$BuildOnly,
    [switch]$NoBuild
)
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    $null=New-Item -ItemType Directory -Force checks/bench
    if (!$NoBuild) {
        windres assets/Oryn.rc -O coff -o checks/bench/icon.o
        if ($LASTEXITCODE) {throw 'Cannot compile icon'}
        g++ -mwindows -o checks/Oryn.Benchmark.exe tests/Benchmark.cpp -Isrc -Itests -std=c++17 -Os -s -static checks/bench/icon.o -lgdiplus -lwinmm -lcrypt32 -lwindowscodecs -ld2d1 -ldwrite -lcomdlg32 -lruntimeobject -ldwmapi -lole32 -loleaut32 -luuid -lshlwapi -lshell32 -lgdi32 -luser32 -ladvapi32 -lpsapi
        if ($LASTEXITCODE) {throw 'Cannot compile benchmark'}
        if ($Tools) {
            if (!(Test-Path release/pdfium.dll)) {throw 'Run .\build.ps1 first for the tools suite.'}
            g++ -Isrc -Itests -std=c++17 -Os -s -mwindows -static -o checks/ToolBench.exe tests/ToolBench.cpp vendor\qr\qrcodegen.cpp release/quirc.o release/identify.o release/decode.o release/version_db.o checks/bench/icon.o -lruntimeobject -lcrypt32 -ldwrite -ld2d1 -lgdiplus -lmfplay -lmfplat -lmfuuid -lwindowscodecs -lbcrypt -lcomctl32 -lcomdlg32 -ldwmapi -lole32 -loleaut32 -luuid -lshlwapi -lshell32 -lgdi32 -luser32 -lpsapi
            if ($LASTEXITCODE) {throw 'Cannot compile tools suite'}
        }
    }
    if ($BuildOnly) {return}
    function Invoke-OrynProbe([string]$Program,[string[]]$Options,[int]$Seconds) {
        $probe=Start-Process -FilePath $Program -WorkingDirectory $PSScriptRoot -WindowStyle Hidden -ArgumentList $Options -PassThru
        if (!$probe.WaitForExit(1000*$Seconds)) {
            $probe.Kill()
            throw "$Program exceeded $Seconds seconds"
        }
        switch ($probe.ExitCode) {
            0 {return}
            3 {throw "Windows could not apply the $name CPU limits"}
            5 {throw 'Benchmark stopped'}
            default {throw "$Program failed ($($probe.ExitCode)). Check checks/bench/$name."}
        }
    }
    foreach ($name in $Profile) {
        $folder="checks/bench/$name"
        $null=New-Item -ItemType Directory -Force $folder
        $options=@('--run',$name,"$folder/report.txt")
        if ($Quick) {$options+='--quick'}
        Write-Host "Testing $name"
        Invoke-OrynProbe .\checks\Oryn.Benchmark.exe $options 150
        Get-Content "$folder/report.txt" | Where-Object {$_ -match '^Bubble.*sync,|^Recovered:'}
        if ($Tools) {
            Invoke-OrynProbe .\checks\ToolBench.exe @($name) 360
            Write-Host "Saved $folder/operations.csv"
        }
    }
} finally {
    Pop-Location
}

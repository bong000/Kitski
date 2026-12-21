[CmdletBinding()]
param(
    [ValidateSet('native','older','budget','potato')]
    [string[]]$Profile = @('native','older','budget','potato'),
    [switch]$Quick,
    [switch]$Tools,
    [switch]$CheckView,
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
        $qr = foreach ($part in 'quirc','identify','decode','version_db') {
            $obj="checks/bench/$part.o"
            gcc -std=c11 -O2 -c "vendor/qr/$part.c" -o $obj
            if ($LASTEXITCODE) {throw "Cannot compile $part"}
            $obj
        }
        $links=@('vendor/qr/qrcodegen.cpp')+$qr+@('checks/bench/icon.o')+(
            '-lruntimeobject -lcrypt32 -ldwrite -ld2d1 -lgdiplus -lmfplay -lmfplat -lmfuuid -lwindowscodecs -lbcrypt -lcomctl32 -lcomdlg32 -ldwmapi -lole32 -loleaut32 -luuid -lshlwapi -lshell32 -lgdi32 -luser32 -lpsapi -lwinmm -ladvapi32' -split ' ')
        g++ -std=c++17 -Os -Isrc -Itests -c tests/Benchmark.cpp -o checks/bench/engine.o
        if ($LASTEXITCODE) {throw 'Cannot compile ring tests'}
        g++ -Isrc -Itests -std=c++17 -Os -s -mwindows -static -o checks/Kitski.Benchmark.exe tests/BenchmarkUI.cpp checks/bench/engine.o @links
        if ($LASTEXITCODE) {throw 'Cannot compile benchmark'}
        if ($CheckView) {
            g++ -Isrc -Itests -std=c++17 -Os -s -static -o checks/bench/TestView.exe tests/BenchmarkViewTest.cpp checks/bench/engine.o @links
            if ($LASTEXITCODE) {throw 'Cannot compile view tests'}
            & .\checks\bench\TestView.exe
            if ($LASTEXITCODE) {throw "View checks failed: $LASTEXITCODE"}
        }
        if ($Tools) {
            if (!(Test-Path release/pdfium.dll)) {throw 'Run .\build.ps1 first for the tools suite.'}
            g++ -Isrc -Itests -std=c++17 -Os -s -mwindows -static -o checks/ToolBench.exe tests/ToolBench.cpp @links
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
        Invoke-OrynProbe .\checks\Kitski.Benchmark.exe $options 150
        Get-Content "$folder/report.txt" | Where-Object {$_ -match '^Bubble.*sync,|^Recovered:'}
        if ($Tools) {
            Invoke-OrynProbe .\checks\ToolBench.exe @($name) 360
            Write-Host "Saved $folder/operations.csv"
        }
    }
} finally {
    Pop-Location
}

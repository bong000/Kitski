# Read community results on demand. Never run commands from issue content.
[CmdletBinding()]
param([string]$JsonPath)
$ErrorActionPreference='Stop'
if ($JsonPath) {
    $json=Get-Content -LiteralPath $JsonPath -Raw
} else {
    $json=gh issue list --repo bong000/Kitski --state all --search 'in:title "Benchmark"' --limit 500 --json number,title,body
    if ($LASTEXITCODE) {throw 'Check GitHub CLI access to bong000/Kitski.'}
}
function Read-BenchmarkValue([string]$Body,[string]$Key,[string]$Unit) {
    $pattern='(?m)^'+[regex]::Escape($Key)+': ([0-9]{1,8}(?:\.[0-9]{1,4})?) '+$Unit+'\r?$'
    if ($Body -cmatch $pattern) {
        return [double]::Parse($Matches[1],[Globalization.CultureInfo]::InvariantCulture)
    }
}
$rows=foreach ($issue in (($json -join "`n") | ConvertFrom-Json)) {
    if ($issue.title -notmatch '^\[Benchmark\] (?:Oryn|Kitski) Benchmark (\d+\.\d+(?:\.\d+)?)' ) {continue}
    $version=$Matches[1]
    $body=[string]$issue.body
    $response=Read-BenchmarkValue $body 'Bubble response' 'ms'
    if ($null -eq $response) {continue}
    $cpu='Unspecified'
    if ($body -match '(?m)^Windows build \d+ \| ([a-zA-Z0-9 (),.+@_-]{1,128}) \| \d+ logical CPUs\r?$') {$cpu=$Matches[1].Trim()}
    [pscustomobject]@{
        Issue=[int]$issue.number
        Version=$version
        CPU=$cpu
        ResponseMs=$response
        P95Ms=Read-BenchmarkValue $body 'Bubble response p95' 'ms'
        OpeningMs=Read-BenchmarkValue $body 'Bubble opening' 'ms'
        ToolOpenMaxMs=Read-BenchmarkValue $body 'Tool opening gap max' 'ms'
        ToolCloseMaxMs=Read-BenchmarkValue $body 'Tool closing gap max' 'ms'
        ResizeP95Ms=Read-BenchmarkValue $body 'Signature resize draw p95' 'ms'
        MemoryMiB=Read-BenchmarkValue $body 'Memory after test' 'MiB'
        OCRms=Read-BenchmarkValue $body 'OCR English' 'ms'
        CutoutMs=Read-BenchmarkValue $body 'Image Cutout' 'ms'
    }
}
$rows | Sort-Object ResponseMs

param([Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$readme = Get-Content -LiteralPath "$root\README.md" -Encoding UTF8 -Raw
$offline = $readme -replace '(?s)<!-- github-gallery -->.*?<!-- /github-gallery -->\r?\n(?:\r?\n)?',''
$offline = $offline -replace '<img src="assets/kitski-header.png"[^>]*>', '<img src="assets/Oryn.svg" width="72" alt="Kitski">'
if ($offline -match 'assets/screenshots/|<!-- /?github-gallery -->') {
    throw 'Check the screenshot gallery markers in README.md.'
}
New-Item -Path "$Destination\docs","$Destination\assets" -ItemType Directory -Force | Out-Null
Copy-Item "$root\docs\*.md","$root\docs\*.csv" -Destination "$Destination\docs" -Force
Copy-Item -LiteralPath "$root\LICENSE" -Destination $Destination -Force
Copy-Item -LiteralPath "$root\assets\Oryn.svg" -Destination "$Destination\assets" -Force
$path = Join-Path (Resolve-Path -LiteralPath $Destination).Path 'README.md'
[IO.File]::WriteAllText($path, $offline, [Text.UTF8Encoding]::new($false))

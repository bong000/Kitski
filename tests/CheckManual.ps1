# Check links in the app manual without requiring a Markdown renderer.
$root = Split-Path $PSScriptRoot -Parent
$manual = @(Get-Item -LiteralPath "$root\README.md") + @(Get-ChildItem "$root\docs" -Filter *.md)
$count = 0
foreach ($page in $manual) {
    $text = Get-Content -LiteralPath $page.FullName -Raw -Encoding UTF8
    foreach ($match in [regex]::Matches($text, '\]\(([^)]+)\)|<img [^>]*src="([^"]+)"')) {
        $link = $match.Groups[1].Value + $match.Groups[2].Value
        if ($link -match '^https?://') {continue}
        $file, $anchor = $link -split '#',2
        $path = if ($file) {Join-Path $page.DirectoryName $file} else {$page.FullName}
        if (!(Test-Path -LiteralPath $path -PathType Leaf)) {throw "Broken link in $($page.Name): $link"}
        if ($anchor) {
            $headings = Get-Content -LiteralPath $path -Encoding UTF8 | Where-Object {$_ -match '^#+ '} |
                ForEach-Object {($_.ToLowerInvariant() -replace '^#+ ','') -replace '[^a-z0-9 -]','' -replace ' ','-'}
            if ($headings -notcontains $anchor) {throw "Unknown section in $($page.Name): $link"}
        }
        $count++
    }
}
Write-Output "Checked $count links in $($manual.Count) manual pages."

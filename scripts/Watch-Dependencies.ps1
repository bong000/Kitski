# Read-only: compare published versions with the last reviewed upstream state.
$ErrorActionPreference='Stop'
$baseline=@(
    @('pypdfium2-team/pypdfium2','5.15.2','5.15.2'),
    @('linebender/resvg','v0.51.0','v0.51.0'),
    @('microsoft/onnxruntime','v1.23.2','v1.32.0'),
    @('nlohmann/json','v3.12.0','v3.12.0'),
    @('yt-dlp/yt-dlp','2026.12.12','2026.12.12'),
    @('GyanD/codexffmpeg','9.1','9.1'),
    @('ggml-org/whisper.cpp','b5907','v1.9.6'),
    @('dlbeer/quirc','92ebeb5430247769c13c7836e6855fd75b75c850','92ebeb5430247769c13c7836e6855fd75b75c850'),
    @('nayuki/QR-Code-generator','9a217d443937f60cc56c1458c39a211d7f2d3af5','9a217d443937f60cc56c1458c39a211d7f2d3af5')
)
$report=@('## Native dependency versions','','Publisher | In Oryn | Last reviewed | Latest | Review','---|---|---|---|---')
$failures=0
foreach($row in $baseline){
    $repo,$pinned,$reviewed=$row
    $commit=$reviewed -match '^[0-9a-f]{40}$'
    $endpoint=if($commit){'commits/HEAD'}else{'releases/latest'}
    $field=if($commit){'.sha'}else{'.tag_name'}
    $latest=gh api "repos/$repo/$endpoint" --jq $field
    if($LASTEXITCODE -or !$latest -or $latest -notmatch '^[A-Za-z0-9_.+-]+$'){
        $failures++;$latest='Unavailable';$status='Retry check'
    }elseif($latest -cne $reviewed){
        $status='New upstream version'
        Write-Warning "$repo changed since the last review."
        if($env:GITHUB_ACTIONS){Write-Output "::warning::$repo has a new upstream version: $latest"}
    }elseif($pinned -cne $reviewed){$status='Different pin; see dependency review'}
    else{$status='Matches'}
    $report+="[$repo](https://github.com/$repo) | $pinned | $reviewed | $latest | $status"
}
$report
if($env:GITHUB_STEP_SUMMARY){$report | Add-Content -LiteralPath $env:GITHUB_STEP_SUMMARY -Encoding UTF8}
if($failures){throw "Could not verify $failures upstream version(s)."}

# Shows that fingerprint.ps1 notices what it must. Changes nothing outside a temporary folder.
$ErrorActionPreference = 'Stop'
$tool = Join-Path $PSScriptRoot '../tools/release/fingerprint.ps1'
$work = Join-Path ([IO.Path]::GetTempPath()) "molecam-fingerprint-$([guid]::NewGuid().ToString('n'))"
function Expect-Refusal($what, $path, $expected) {
    $refused = $false
    try { & $tool $path $expected } catch { $refused = "$_" -match 'is not what the build made' }
    if (-not $refused) { throw "${what}: not refused" }
    Write-Host "${what}: refused"
}
try {
    New-Item "$work/a/models" -ItemType Directory -Force | Out-Null
    Set-Content "$work/a/one.exe" 'one'; Set-Content "$work/a/models/two" 'two'
    $good = & $tool "$work/a"; $file = & $tool "$work/a/one.exe"
    Copy-Item "$work/a" "$work/b" -Recurse
    & $tool "$work/b" $good; & $tool "$work/b/one.exe" $file
    Expect-Refusal 'no fingerprint' "$work/b" ''
    Set-Content "$work/b/models/two" 'too'; Expect-Refusal 'a changed file' "$work/b" $good; Set-Content "$work/b/models/two" 'two'
    Set-Content "$work/b/extra.dll" 'x';    Expect-Refusal 'an added file' "$work/b" $good; Remove-Item "$work/b/extra.dll"
    Rename-Item "$work/b/one.exe" 'won.exe'; Expect-Refusal 'a renamed file' "$work/b" $good; Rename-Item "$work/b/won.exe" 'one.exe'
    Remove-Item "$work/b/models/two";       Expect-Refusal 'a missing file' "$work/b" $good
    Set-Content "$work/b/one.exe" 'two';    Expect-Refusal 'a changed single file' "$work/b/one.exe" $file
} finally { Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue }
exit 0

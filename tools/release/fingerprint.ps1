# One SHA-256 for a file, or for a folder: the names and contents of everything in it. The build hands it from job to job as text, apart from
# the files themselves, so that a release signs exactly what the build made.
#   fingerprint.ps1 <path>            shows it
#   fingerprint.ps1 <path> <expected> stops unless it is the same. An empty one never is
param([Parameter(Mandatory)][string]$Path, [AllowEmptyString()][string]$Expected)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $Path).Path
if (Test-Path -LiteralPath $root -PathType Leaf) {
    $hash = (Get-FileHash -LiteralPath $root).Hash
} else {
    $lines = @(Get-ChildItem -LiteralPath $root -Recurse -File -Force | ForEach-Object {
        "$([IO.Path]::GetRelativePath($root, $_.FullName).Replace('\', '/'))`t$((Get-FileHash -LiteralPath $_.FullName).Hash)"
    })
    if (-not $lines) { throw "There is nothing in $Path" }
    [Array]::Sort($lines, [StringComparer]::Ordinal)
    $hash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($lines -join "`n")))
}
if (-not $PSBoundParameters.ContainsKey('Expected')) { return $hash }
if ($hash -ne $Expected) { throw "$(Split-Path $root -Leaf) is not what the build made" }
Write-Host "$(Split-Path $root -Leaf): exactly what the build made"

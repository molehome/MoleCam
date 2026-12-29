# Copies each program that a release signed to a folder, under a name of its own, so that each can be given to VirusTotal and Microsoft by
# itself. Says what the SHA-256 of each is. The setup program is on the release already. Nothing here changes a file.
param([Parameter(Mandatory)][string]$Arm, [Parameter(Mandatory)][string]$Intel, [Parameter(Mandatory)][string]$Setup, [Parameter(Mandatory)][string]$To)
$ErrorActionPreference = 'Stop'
New-Item $To -ItemType Directory -Force | Out-Null
$rows = @('| File | SHA-256, and what VirusTotal says once it has the file |', '|---|---|')
function Get-Row([string]$Name, [string]$File) {
    $hash = (Get-FileHash -LiteralPath $File).Hash.ToLower()
    "| ``$Name`` | [``$hash``](https://www.virustotal.com/gui/file/$hash) |"
}
$rows += Get-Row 'MoleCam-setup.exe' $Setup
foreach ($cpu in @('arm64', $Arm), @('x64', $Intel)) {
    foreach ($name in 'MoleCam.exe', 'MoleCamUpdate.exe', 'MoleCamSource.dll') {
        $from = Join-Path $cpu[1] $name
        $as = "$([IO.Path]::GetFileNameWithoutExtension($name))-$($cpu[0])$([IO.Path]::GetExtension($name))"
        Copy-Item -LiteralPath $from (Join-Path $To $as)
        if ((Get-FileHash (Join-Path $To $as)).Hash -ne (Get-FileHash -LiteralPath $from).Hash) { throw "$as is not a true copy" }
        $rows += Get-Row $as (Join-Path $To $as)
    }
}
$rows | Set-Content (Join-Path $To 'fingerprints.md')
if ($env:GITHUB_STEP_SUMMARY) { $rows | Add-Content $env:GITHUB_STEP_SUMMARY }
$rows | Write-Host

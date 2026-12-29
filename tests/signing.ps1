# What must go wrong when signing does go wrong, without going near Certum. Needs ssign.exe, and any program of ours that is not signed.
param([Parameter(Mandatory)][string]$Ssign, [Parameter(Mandatory)][string]$Program)
$ErrorActionPreference = 'Stop'
$tools = (Resolve-Path (Join-Path $PSScriptRoot '../tools/release')).Path
$work = Join-Path ([IO.Path]::GetTempPath()) "molecam-signing-$([guid]::NewGuid().ToString('n'))"
New-Item "$work/tools", "$work/login" -ItemType Directory -Force | Out-Null
Copy-Item "$tools/*" "$work/tools"
Copy-Item $Program "$work/program.exe"
$was = (Get-FileHash "$work/program.exe").Hash

function Expect-Refusal([string]$What, [string]$Want) {
    $said = (& pwsh -NoProfile -NonInteractive -File "$work/tools/sign_file.ps1" "$work/program.exe" 2>&1 | Out-String)
    if (-not $LASTEXITCODE) { throw "${What}: it did not stop" }
    $plain = ($said -replace '\e\[[0-9;]*m' -replace '[\s|]+', ' ')   # PowerShell colours and folds its errors
    if ($plain -notmatch [regex]::Escape($Want)) { throw "${What}: it did not say '$Want'" }
    if ($plain -match 'not-a-secret|nobody@example') { throw "${What}: it showed what must stay hidden" }
    if ((Get-FileHash "$work/program.exe").Hash -ne $was) { throw "${What}: it changed the file" }
    Write-Host "${What}: refused, and nothing shown"
}
try {
    $env:MOLECAM_SIGN = 'certum'; $env:MOLECAM_SSIGN = (Resolve-Path $Ssign).Path; $env:XDG_RUNTIME_DIR = "$work/login"
    $env:CERTUM_EMAIL = 'nobody@example.com'; $env:CERTUM_OTP = 'not-a-secret-1890'
    Set-Content "$work/tools/certificate.psd1" "@{ Serial = ''; Publisher = '' }"
    Expect-Refusal 'No certificate yet' 'There is no certificate yet'
    Set-Content "$work/tools/certificate.psd1" "@{ Serial = '12AB'; Publisher = 'Nobody' }"
    Expect-Refusal 'A wrong login secret' 'CERTUM_OTP is not a login secret'   # ssign finds this out before it goes online
    $env:MOLECAM_SIGN = ''
    Expect-Refusal 'No kind of signing chosen' 'MOLECAM_SIGN must be'
} finally {
    Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue
    Remove-Item Env:MOLECAM_SIGN, Env:MOLECAM_SSIGN, Env:XDG_RUNTIME_DIR, Env:CERTUM_EMAIL, Env:CERTUM_OTP -ErrorAction SilentlyContinue
}
exit 0

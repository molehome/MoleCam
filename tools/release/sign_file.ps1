# Signs one file for Windows, and checks the result. Used by make_signed.ps1, and by Inno Setup for the setup program and the uninstaller.
#   MOLECAM_SIGN = certum     with the real certificate, through ssign (MOLECAM_SSIGN)
#   MOLECAM_SIGN = rehearsal  with a throwaway one (MOLECAM_REHEARSAL is its thumbprint)
param([Parameter(Mandatory)][string]$File)
$ErrorActionPreference = 'Stop'
$File = (Resolve-Path -LiteralPath $File).Path
$name = Split-Path $File -Leaf

# SHA-256 of the first $Length bytes without the three things that signing may change: the checksum, and where the signature is and its size
function Get-ProgramHash([byte[]]$Bytes, [int]$Length) {
    $pe = [BitConverter]::ToInt32($Bytes, 60)
    if ([BitConverter]::ToUInt32($Bytes, $pe) -ne 0x4550) { throw "$name is not a program" }
    $optional = $pe + 24
    $table = $optional + $(if ([BitConverter]::ToUInt16($Bytes, $optional) -eq 0x20B) { 112 } else { 96 }) + 32
    $hash = [Security.Cryptography.IncrementalHash]::CreateHash([Security.Cryptography.HashAlgorithmName]::SHA256)
    $hash.AppendData($Bytes, 0, $optional + 64)
    $hash.AppendData($Bytes, $optional + 68, $table - $optional - 68)
    $hash.AppendData($Bytes, $table + 8, $Length - $table - 8)
    [Convert]::ToHexString($hash.GetHashAndReset())
}

$before = [IO.File]::ReadAllBytes($File)
$was = Get-ProgramHash $before $before.Length

if ($env:MOLECAM_SIGN -eq 'certum') {
    $certificate = Import-PowerShellDataFile (Join-Path $PSScriptRoot 'certificate.psd1')
    if (-not $certificate.Serial -or -not $certificate.Publisher) { throw 'There is no certificate yet. See docs/RELEASING.md' }
    # What it says is never shown, because this log is public. Only the reasons below are.
    $ErrorActionPreference = 'Continue'
    $said = (& $env:MOLECAM_SSIGN --cert-serial $certificate.Serial --name MoleCam --url https://molecam.fyi $File 2>&1 | Out-String)
    $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    if ($code) {
        $why = switch -Regex ($said) {
            'invalid TOTP seed'               { 'CERTUM_OTP is not a login secret'; break }
            'no authorization code after login' { 'Certum refused the email address or the code'; break }
            'no certificate matching serial'  { 'the account has no certificate with the serial number in certificate.psd1'; break }
            'does not verify'                 { 'the signature does not match the certificate'; break }
            'timestamp'                       { 'the timestamp failed'; break }
            'already has a signature'         { 'the file is signed already'; break }
            default                           { 'no safe detail to show' }
        }
        throw "Could not sign ${name}: $why"
    }
} elseif ($env:MOLECAM_SIGN -eq 'rehearsal') {
    $throwaway = Get-Item "Cert:\CurrentUser\My\$env:MOLECAM_REHEARSAL"
    Set-AuthenticodeSignature -LiteralPath $File -Certificate $throwaway -HashAlgorithm SHA256 | Out-Null
} else { throw 'MOLECAM_SIGN must be certum or rehearsal' }

$after = [IO.File]::ReadAllBytes($File)
if ($after.Length -le $before.Length -or (Get-ProgramHash $after $before.Length) -ne $was) { throw "Signing changed more of $name than its signature" }
& (Join-Path $PSScriptRoot 'check_signed.ps1') $File

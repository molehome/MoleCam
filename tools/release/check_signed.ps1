# Asks Windows whether these files are signed, and by the right certificate. MOLECAM_SIGN is as in sign_file.ps1.
param([Parameter(Mandatory)][string[]]$Files)
$ErrorActionPreference = 'Stop'
foreach ($file in $Files) {
    $name = Split-Path $file -Leaf
    $signature = Get-AuthenticodeSignature -LiteralPath $file
    if ($signature.Status -ne 'Valid') { throw "Windows does not accept the signature on ${name}: $($signature.Status)" }
    $by = $signature.SignerCertificate
    if ($env:MOLECAM_SIGN -eq 'certum') {
        $certificate = Import-PowerShellDataFile (Join-Path $PSScriptRoot 'certificate.psd1')
        $want = ($certificate.Serial -replace '[^0-9A-Fa-f]').TrimStart('0')
        $publisher = $by.GetNameInfo([Security.Cryptography.X509Certificates.X509NameType]::SimpleName, $false)
        if (-not $want -or $by.SerialNumber.TrimStart('0') -ne $want) { throw "$name is signed with another certificate" }
        if ($publisher -cne $certificate.Publisher) { throw "$name says that its publisher is $publisher" }
        # Without the time, the signature would stop counting on the day that the certificate runs out.
        if (-not $signature.TimeStamperCertificate) { throw "The signature on $name does not say when it was made" }
    } elseif ($env:MOLECAM_SIGN -eq 'rehearsal') {
        if ($by.Thumbprint -ne $env:MOLECAM_REHEARSAL) { throw "$name is signed with another certificate" }
    } else { throw 'MOLECAM_SIGN must be certum or rehearsal' }
    Write-Host "Signed: $name, by $($by.Subject)"
}

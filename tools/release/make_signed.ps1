# Signs our own programs, makes the setup program from them, and signs that and its uninstaller.
#   make_signed.ps1 -Arm <folder packaged for ARM> -Intel <and for Intel> -To <folder> -Ssign <ssign.exe>   with the real certificate
#   make_signed.ps1 -Arm ... -Intel ... -To ... -Rehearse                                       with a throwaway one. For throwaway machines only
# The real one needs CERTUM_EMAIL and CERTUM_OTP. Neither is ever written down or shown.
param([Parameter(Mandatory)][string]$Arm, [Parameter(Mandatory)][string]$Intel, [Parameter(Mandatory)][string]$To, [string]$Ssign, [switch]$Rehearse)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$version = [regex]::Match((Get-Content (Join-Path $root 'CMakeLists.txt') -Raw), 'VERSION (\d+\.\d+\.\d+)').Groups[1].Value
$Arm = (Resolve-Path $Arm).Path; $Intel = (Resolve-Path $Intel).Path
$To = (New-Item $To -ItemType Directory -Force).FullName
$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $iscc)) { throw 'Inno Setup 6 is not here' }

# GitHub lets every step of this job ask for a build record. Nothing below needs to.
Remove-Item Env:ACTIONS_ID_TOKEN_REQUEST_TOKEN, Env:ACTIONS_ID_TOKEN_REQUEST_URL -ErrorAction SilentlyContinue

# ssign keeps its login here for a few minutes, so that one login does for every file. It goes again at the end, whatever happens.
$login = Join-Path ([IO.Path]::GetTempPath()) "molecam-login-$([guid]::NewGuid().ToString('n'))"
New-Item $login -ItemType Directory | Out-Null
$env:XDG_RUNTIME_DIR = $login
try {
    if ($Rehearse) {
        $env:MOLECAM_SIGN = 'rehearsal'
        $throwaway = New-SelfSignedCertificate -Type CodeSigningCert -Subject 'CN=MoleCam rehearsal, not a real signature' -CertStoreLocation Cert:\CurrentUser\My -NotAfter (Get-Date).AddDays(1)
        $env:MOLECAM_REHEARSAL = $throwaway.Thumbprint
        $trusted = [Security.Cryptography.X509Certificates.X509Store]::new('Root', 'LocalMachine')   # so that this machine believes it
        $trusted.Open('ReadWrite')
        $trusted.Add([Security.Cryptography.X509Certificates.X509Certificate2]::new([byte[]]$throwaway.RawData))
        $trusted.Close()
    } else {
        if (-not $env:CERTUM_EMAIL -or -not $env:CERTUM_OTP) { throw 'CERTUM_EMAIL and CERTUM_OTP are not set. See docs/RELEASING.md' }
        $env:MOLECAM_SIGN = 'certum'
        $env:MOLECAM_SSIGN = (Resolve-Path $Ssign).Path
    }

    foreach ($folder in $Arm, $Intel) {
        foreach ($name in 'MoleCam.exe', 'MoleCamUpdate.exe', 'MoleCamSource.dll', 'molecam-probe.exe') {
            & (Join-Path $PSScriptRoot 'sign_file.ps1') (Join-Path $folder $name)
        }
        # Nothing of ours may be missed
        foreach ($f in Get-ChildItem $folder -Recurse -File -Include *.exe, *.dll) {
            if ((Get-AuthenticodeSignature -LiteralPath $f.FullName).Status -ne 'Valid') { throw "$($f.Name) is not signed" }
        }
    }

    # The login above is enough for the rest, so the secret behind it goes before Inno Setup starts.
    if (-not $Rehearse) { $env:CERTUM_OTP = 'gone' }
    $sign = "pwsh -NoProfile -NonInteractive -File `$q$(Join-Path $PSScriptRoot 'sign_file.ps1')`$q `$f"
    & $iscc /Qp "/Smolecam=$sign" /DSign "/DArm=$Arm" "/DIntel=$Intel" "/DVersion=$version" "/O$To" (Join-Path $root 'installer/molecam.iss')
    if ($LASTEXITCODE) { throw 'Could not make the setup program' }
    & (Join-Path $PSScriptRoot 'check_signed.ps1') (Join-Path $To 'MoleCam-setup.exe')
} finally {
    Remove-Item $login -Recurse -Force -ErrorAction SilentlyContinue
    if (Test-Path $login) { Write-Warning 'The login could not be deleted' }
    Remove-Item Env:CERTUM_OTP, Env:CERTUM_EMAIL, Env:XDG_RUNTIME_DIR -ErrorAction SilentlyContinue
}

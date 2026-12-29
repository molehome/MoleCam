# Installs a signed setup program, asks Windows about every file of ours that it put there, and removes it. For throwaway machines only.
# It comes after make_signed.ps1, in the same PowerShell, which sets which certificate to expect.
param([Parameter(Mandatory)][string]$Setup)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'setup.ps1')
$check = Join-Path $PSScriptRoot '../tools/release/check_signed.ps1'
$to = Join-Path $env:ProgramFiles 'MoleCam'
Invoke-Setup (Resolve-Path $Setup).Path
& $check (@('MoleCam.exe', 'MoleCamUpdate.exe', 'MoleCamSource.dll', 'molecam-probe.exe', 'unins000.exe') | ForEach-Object { Join-Path $to $_ })
Uninstall-MoleCam
if (Test-Path $to) { throw 'It did not remove itself' }
Write-Host 'Signed setup program: installed, checked and removed'

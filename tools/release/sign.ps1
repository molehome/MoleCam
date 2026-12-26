# Writes update.txt and update.sig beside a setup program. The key comes from $env:UPDATE_KEY, and is never written anywhere.
param([Parameter(Mandatory)][string]$Setup, [Parameter(Mandatory)][ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version, [string]$PublicKey)
$ErrorActionPreference = 'Stop'
if (-not $env:UPDATE_KEY) { throw 'UPDATE_KEY is not set. See docs/RELEASING.md' }
$Setup = (Resolve-Path $Setup).Path
$folder = Split-Path $Setup
$text = "MoleCam update 1`nversion $Version`nfile MoleCam-setup.exe`nsize $((Get-Item $Setup).Length)`nsha256 $((Get-FileHash $Setup).Hash.ToLower())`n"
$bytes = [Text.Encoding]::ASCII.GetBytes($text)

$cng = [Security.Cryptography.CngKey]
$key = $cng::Import([Convert]::FromBase64String($env:UPDATE_KEY.Trim()), [Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
$signer = New-Object Security.Cryptography.ECDsaCng $key
$signature = $signer.SignData($bytes, [Security.Cryptography.HashAlgorithmName]::SHA256)
if ($signature.Length -ne 64) { throw 'That is not a P-256 key' }
$public = -join ($key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob)[8..71] | ForEach-Object { $_.ToString('x2') })
if (-not $PublicKey) { $PublicKey = [regex]::Match((Get-Content (Join-Path $PSScriptRoot '../../update/key.h') -Raw), 'MOLECAM_UPDATE_KEY "([0-9a-fA-F]*)"').Groups[1].Value }
if ($public -ne $PublicKey) { throw 'This key does not match the one that MoleCam trusts, in update/key.h' }

[IO.File]::WriteAllBytes((Join-Path $folder 'update.txt'), $bytes)
[IO.File]::WriteAllBytes((Join-Path $folder 'update.sig'), $signature)
Write-Host $text

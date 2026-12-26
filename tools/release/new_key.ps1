# Makes the key that signs updates. Run it once, on your own computer. See docs/RELEASING.md.
# The private half goes to the clipboard and nowhere else. The public half is printed, and belongs in update/key.h.
$ErrorActionPreference = 'Stop'
$how = New-Object Security.Cryptography.CngKeyCreationParameters
$how.ExportPolicy = [Security.Cryptography.CngExportPolicies]::AllowPlaintextExport
$key = [Security.Cryptography.CngKey]::Create([Security.Cryptography.CngAlgorithm]::ECDsaP256, [NullString]::Value, $how)   # no name, so Windows does not keep it
if (-not $key.IsEphemeral) { $key.Delete(); throw 'Windows kept a copy of the key, so it has been deleted. Nothing was made.' }
$private = $key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
Set-Clipboard ([Convert]::ToBase64String($private))
Write-Host "`nPRIVATE half: on your clipboard. Never paste it into a chat, an email or a file."
Write-Host "PUBLIC half, safe to share:`n"
Write-Host (-join ($private[8..71] | ForEach-Object { $_.ToString('x2') })) -ForegroundColor Green
Write-Host "`nWhen you have saved the private half, clear the clipboard:  Set-Clipboard ' '"

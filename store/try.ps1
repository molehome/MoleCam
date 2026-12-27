# Can Windows' camera service use MoleCam's camera from inside a Store (MSIX) package? For throwaway machines only.
param([string]$Files, [string]$Cpu)
$ErrorActionPreference = 'Continue'; $PSStyle.OutputRendering = 'PlainText'
$probe = (Resolve-Path "$Files\molecam-probe.exe").Path
function Step($t) { Write-Host "`n=== $t" }
function Look($want) { $o = & $probe $want 5 2>&1; $ok = $LASTEXITCODE -eq 0; Write-Host "$($ok ? 'YES' : 'NO ')  shows $want : $o"; $ok }
$results = [ordered]@{}

Step 'Make the package'
$at = "$pwd\package"; New-Item $at -ItemType Directory -Force | Out-Null
Copy-Item "$Files\*" $at -Recurse -Exclude MoleCamUpdate.exe, molecam-probe.exe
(Get-Content store\AppxManifest.xml -Raw).Replace('@CPU@', $Cpu) | Set-Content "$at\AppxManifest.xml" -Encoding utf8
Add-Type -AssemblyName System.Drawing
foreach ($n in 44, 150) { $b = [Drawing.Bitmap]::new($n, $n); $g = [Drawing.Graphics]::FromImage($b); $g.FillEllipse([Drawing.Brushes]::Orange, 0, 0, $n, $n); $b.Save("$at\logo$n.png"); $g.Dispose(); $b.Dispose() }
$kit = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\*\x64\makeappx.exe" | Sort-Object FullName | Select-Object -Last 1
& $kit.FullName pack /o /d $at /p test.msix | Select-Object -Last 2 | Out-Host
if ($LASTEXITCODE) { exit 1 }
$cert = New-SelfSignedCertificate -Type Custom -Subject 'CN=MoleCam store test' -KeyUsage DigitalSignature -CertStoreLocation Cert:\CurrentUser\My -TextExtension '2.5.29.37={text}1.3.6.1.5.5.7.3.3', '2.5.29.19={text}'
[IO.File]::WriteAllBytes("$pwd\test.cer", $cert.RawData)
certutil -addstore TrustedPeople test.cer | Out-Host
& "$($kit.DirectoryName)\signtool.exe" sign /fd SHA256 /sha1 $cert.Thumbprint test.msix | Out-Host

Step 'Install it, with nothing else of MoleCam on this computer'
Write-Host "Registered the old way: $(Test-Path 'HKLM:\Software\Classes\CLSID\{B6C1F0A7-6B0E-4C53-9C2D-2E5A7F41D3C8}')"
Add-AppxPackage test.msix -ErrorAction Stop
$p = Get-AppxPackage molehome.MoleCamTest; $p | Format-List PackageFullName, InstallLocation, Status, SignatureKind | Out-Host
foreach ($h in 'HKLM:', 'HKCU:') { foreach ($k in 'webcam', 'webcam\NonPackaged', "webcam\$($p.PackageFamilyName)") {
    $r = "$h\Software\Microsoft\Windows\CurrentVersion\CapabilityAccessManager\ConsentStore\$k"
    if (-not (Test-Path $r)) { New-Item $r -Force | Out-Null }; Set-ItemProperty $r Value Allow } }
Restart-Service camsvc -Force
icacls "$($p.InstallLocation)\MoleCamSource.dll" | Out-Host

function Show-Log { foreach ($l in "$env:LOCALAPPDATA\Packages\$($p.PackageFamilyName)\LocalCache\Local\MoleCam\log.txt", "$env:LOCALAPPDATA\MoleCam\log.txt") { if (Test-Path $l) { Write-Host "--- $l"; Get-Content $l | Out-Host } } }
function Modules { Get-Process svchost | ForEach-Object { $s = $_; try { $s.Modules | Where-Object ModuleName -eq 'MoleCamSource.dll' | ForEach-Object { Write-Host "loaded in service $($s.Id): $($_.FileName)" } } catch {} } }
$alias = "$env:LOCALAPPDATA\Microsoft\WindowsApps\molecam-test.exe"

Step 'Start it as an ordinary user, not administrator'
runas /trustlevel:0x20000 "`"$alias`" --test-pattern --quiet" | Out-Host
Start-Sleep 10; $a = Get-Process MoleCam -ErrorAction SilentlyContinue; Write-Host "running: $($a.Path)"
$results['ordinary user: started'] = [bool]$a
$results['ordinary user: live picture'] = Look pattern
Show-Log
if (-not $results['ordinary user: live picture']) {
    Step 'Again, as administrator'
    $a | Stop-Process -Force -ErrorAction SilentlyContinue; Start-Sleep 2
    Start-Process $alias '--test-pattern', '--quiet'; Start-Sleep 10
    $a = Get-Process MoleCam -ErrorAction SilentlyContinue; Write-Host "running: $($a.Path)"
    $results['administrator: started'] = [bool]$a
    $results['administrator: live picture'] = Look pattern
    Show-Log
}
$w = Start-Process $probe 'watch', '8' -PassThru -WindowStyle Hidden; Start-Sleep 4; Modules; $w | Wait-Process -Timeout 20 -ErrorAction SilentlyContinue

Step 'App closed: the camera should stay and show the card'
Get-Process MoleCam -ErrorAction SilentlyContinue | Stop-Process -Force; Start-Sleep 2
$results['app closed: card'] = Look card

Step 'Remove it: is a dead camera left behind?'
Remove-AppxPackage $p.PackageFullName; Start-Sleep 5
$o = & $probe '' 1 2>&1; Write-Host "$o"
$results['removed: camera gone'] = -not ("$o" -match 'Camera: MoleCam')
Get-PnpDevice -Class Camera, SoftwareDevice -ErrorAction SilentlyContinue | Where-Object FriendlyName -Match 'MoleCam' | Format-Table Status, FriendlyName, InstanceId | Out-Host

Step 'What the camera service said'
Get-WinEvent -LogName 'Microsoft-Windows-AppModel-Runtime/Admin', 'Microsoft-Windows-MF-FrameServer/Camera_FrameServer', 'System' -MaxEvents 60 -ErrorAction SilentlyContinue | Where-Object { $_.TimeCreated -gt (Get-Date).AddMinutes(-6) -and $_.Message -match 'MoleCam|FrameServer|b6c1f0a7' } | Format-Table TimeCreated, Id, Message -Wrap | Out-Host
Step 'Results'
$results.GetEnumerator() | ForEach-Object { Write-Host "RESULT  $($_.Value ? 'YES' : 'NO ')  $($_.Key)" }
exit 0

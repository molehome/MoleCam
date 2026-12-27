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


Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes, System.Windows.Forms
$clsid = '{B6C1F0A7-6B0E-4C53-9C2D-2E5A7F41D3C8}'
$old = "HKLM:\Software\Classes\CLSID\$clsid"
New-Item shots -ItemType Directory -Force | Out-Null
function Shot($n) { try { $r = [Windows.Forms.SystemInformation]::VirtualScreen; $b = [Drawing.Bitmap]::new($r.Width, $r.Height); [Drawing.Graphics]::FromImage($b).CopyFromScreen($r.Location, [Drawing.Point]::Empty, $r.Size); $b.Save("$pwd\shots\$n.png") } catch { Write-Host "no picture: $_" } }
function Consent { foreach ($h in 'HKLM:', 'HKCU:') { foreach ($k in 'webcam', "webcam\$($p.PackageFamilyName)") { $r = "$h\Software\Microsoft\Windows\CurrentVersion\CapabilityAccessManager\ConsentStore\$k"; Write-Host "  consent $h $k = $((Get-ItemProperty $r -ErrorAction SilentlyContinue).Value)" } } }
# Says yes to Windows' question about the camera, as a person would
function Say-Yes {
    foreach ($w in [Windows.Automation.AutomationElement]::RootElement.FindAll('Children', [Windows.Automation.Condition]::TrueCondition)) {
        Write-Host "  window: '$($w.Current.Name)' $($w.Current.ClassName)"
        $isButton = [Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::ControlTypeProperty, [Windows.Automation.ControlType]::Button)
        foreach ($b in $w.FindAll('Descendants', $isButton)) { if ($b.Current.Name -match '^(Yes|Allow)$') { Write-Host "  pressing '$($b.Current.Name)'"; $b.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke(); return } } } }
# Can this class be made, by us and by the account that the camera service uses?
$make = "try { `$o = [Activator]::CreateInstance([Type]::GetTypeFromCLSID('$clsid')); 'made' } catch { `$e = `$_.Exception; while (`$e.InnerException) { `$e = `$e.InnerException }; '{0:X8} {1}' -f `$e.HResult, `$e.Message }"
function Visible {
    Write-Host "  class, for us: $(powershell -NoProfile -Command $make)"
    Remove-Item C:\Users\Public\ls.txt -ErrorAction SilentlyContinue
    Set-Content C:\Users\Public\ls.ps1 "`$r = & { $make }; Set-Content C:\Users\Public\ls.txt `$r"
    icacls C:\Users\Public /grant '*S-1-5-19:(OI)(CI)M' | Out-Null
    schtasks /create /f /tn ls /ru 'NT AUTHORITY\LOCAL SERVICE' /sc once /st 00:00 /tr 'powershell -NoProfile -ExecutionPolicy Bypass -File C:\Users\Public\ls.ps1' 2>$null | Out-Null
    schtasks /run /tn ls | Out-Null; Start-Sleep 8
    Write-Host "  class, for the camera service's account: $(Get-Content C:\Users\Public\ls.txt -ErrorAction SilentlyContinue)"
}
function Try-It($name) {
    Step $name
    Get-Process MoleCam -ErrorAction SilentlyContinue | Stop-Process -Force; Start-Sleep 1
    $t = Get-Date
    runas /trustlevel:0x20000 "`"$alias`" --test-pattern --quiet" | Out-Null
    Start-Sleep 6; Shot ($name -replace '\W', '_'); Say-Yes; Start-Sleep 5
    $a = Get-Process MoleCam -ErrorAction SilentlyContinue
    $results["$name -> app running"] = [bool]$a; $results["$name -> live picture"] = Look pattern
    if ($a) { $w = Start-Process $probe 'watch', '6' -PassThru -WindowStyle Hidden; Start-Sleep 3; Modules; $w | Wait-Process -Timeout 15 -ErrorAction SilentlyContinue }
    Get-Process MoleCam -ErrorAction SilentlyContinue | Stop-Process -Force; Start-Sleep 2
    $results["$name -> card when closed"] = Look card
    Consent
    Get-WinEvent -LogName 'Microsoft-Windows-MF-FrameServer/Camera_FrameServer' -ErrorAction SilentlyContinue | Where-Object { $_.TimeCreated -gt $t -and $_.Message -match 'hr: 0x8' } | Select-Object -First 4 | ForEach-Object { Write-Host "  service: $($_.Message)" }
}
[Environment]::OSVersion.VersionString | Out-Host; Consent; Visible
Try-It '1 packaged only'
Step 'Now also registered for the whole computer, pointing into the package'
New-Item "$old\InprocServer32" -Force | Out-Null
Set-ItemProperty "$old\InprocServer32" '(default)' "$($p.InstallLocation)\MoleCamSource.dll"; Set-ItemProperty "$old\InprocServer32" ThreadingModel Both
Visible
Try-It '2 package plus machine registration'
Remove-Item $old -Recurse -Force
Restart-Service FrameServer, FrameServerMonitor -Force -ErrorAction SilentlyContinue
Try-It '3 packaged only again'
Show-Log
$there = "$(& $probe '' 1 2>&1)"
Step 'Remove it: is a dead camera left behind?'
Write-Host "before: $there"
Remove-AppxPackage $p.PackageFullName; Start-Sleep 5
$o = & $probe '' 1 2>&1; Write-Host "after: $o"
$results['camera left behind after removal'] = "$o" -match 'Camera: MoleCam'
Step 'Results'
$results.GetEnumerator() | ForEach-Object { Write-Host "RESULT  $($_.Value ? 'YES' : 'NO ')  $($_.Key)" }
exit 0

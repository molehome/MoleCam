#Requires -RunAsAdministrator
# Installs WinCam Motion for this computer. Run it again to update.
[CmdletBinding()] param([switch]$NoStart)
$ErrorActionPreference = 'Stop'
$from = $PSScriptRoot
$to = Join-Path $env:ProgramFiles 'WinCam Motion'
$needed = 'WinCamMotion.exe', 'WinCamMotionSource.dll', 'onnxruntime.dll', 'models\palm.onnx', 'models\hand.onnx', 'models\face.onnx', 'models\person.onnx', 'uninstall.ps1'
$rule = 'WinCam Motion: no network'

if ([Environment]::OSVersion.Version.Build -lt 22000) { throw 'WinCam Motion needs Windows 11.' }
foreach ($f in $needed) { if (-not (Test-Path (Join-Path $from $f))) { throw "$f is missing. Extract the whole zip first." } }

# The DLL must match the computer, because it runs inside a Windows service.
$bytes = [IO.File]::ReadAllBytes((Join-Path $from 'WinCamMotionSource.dll'))
$machine = [BitConverter]::ToUInt16($bytes, [BitConverter]::ToInt32($bytes, 0x3C) + 4)
$built = @{ 0xAA64 = 'Arm64'; 0x8664 = 'X64' }[[int]$machine]
$pc = [Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
if ($built -ne $pc) { throw "This download is for $built and this computer is $pc." }

Get-Process WinCamMotion -ErrorAction SilentlyContinue | Where-Object Path -EQ (Join-Path $to 'WinCamMotion.exe') | Stop-Process -Force
# Windows keeps the old DLL open. Its camera services start again by themselves when next needed.
if (Test-Path $to) { Stop-Service FrameServerMonitor, FrameServer -Force -ErrorAction SilentlyContinue; Start-Sleep 1 }

if (Test-Path $to) { Remove-Item "$to\*" -Recurse -Force }   # nothing old left over
New-Item -ItemType Directory -Force $to | Out-Null
Get-ChildItem $from -Exclude 'install.ps1' | Copy-Item -Destination $to -Recurse -Force
Get-ChildItem $to -Recurse -File | Unblock-File

$dll = Join-Path $to 'WinCamMotionSource.dll'
$r = Start-Process "$env:SystemRoot\System32\regsvr32.exe" -ArgumentList '/s', "`"$dll`"" -Wait -PassThru
if ($r.ExitCode) { throw "Windows would not register the camera (regsvr32 returned $($r.ExitCode))." }

# The app has no reason to use the network, so do not let it.
try {
    Get-NetFirewallRule -DisplayName $rule -ErrorAction SilentlyContinue | Remove-NetFirewallRule
    New-NetFirewallRule -DisplayName $rule -Direction Outbound -Action Block -Program (Join-Path $to 'WinCamMotion.exe') | Out-Null
} catch { Write-Warning "Could not add the firewall rule that keeps the app off the network: $_" }

$menu = Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'WinCam Motion.lnk'
$link = (New-Object -ComObject WScript.Shell).CreateShortcut($menu)
$link.TargetPath = Join-Path $to 'WinCamMotion.exe'
$link.Save()

# Through Explorer, so that the app runs as you and not as administrator.
if (-not $NoStart) { Start-Process explorer.exe -ArgumentList "`"$menu`"" }
Write-Host "Installed in $to. In your call, choose the camera called WinCam Motion."

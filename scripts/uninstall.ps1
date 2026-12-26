#Requires -RunAsAdministrator
# Removes WinCam Motion, its camera, its settings and its log.
$ErrorActionPreference = 'Stop'
$to = Join-Path $env:ProgramFiles 'WinCam Motion'
$exe = Join-Path $to 'WinCamMotion.exe'
$dll = Join-Path $to 'WinCamMotionSource.dll'

Get-Process WinCamMotion -ErrorAction SilentlyContinue | Where-Object Path -EQ $exe | Stop-Process -Force
if (Test-Path $exe) {
    $r = Start-Process $exe -ArgumentList '--unregister', '--quiet' -Wait -PassThru
    if ($r.ExitCode) { Write-Warning 'The camera could not be taken off the list. See %LOCALAPPDATA%\WinCamMotion\log.txt' }
}
if (Test-Path $dll) { Start-Process "$env:SystemRoot\System32\regsvr32.exe" -ArgumentList '/u', '/s', "`"$dll`"" -Wait }
Stop-Service FrameServerMonitor, FrameServer -Force -ErrorAction SilentlyContinue
Start-Sleep 1

Get-NetFirewallRule -DisplayName 'WinCam Motion: no network' -ErrorAction SilentlyContinue | Remove-NetFirewallRule
Remove-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' WinCamMotion -ErrorAction SilentlyContinue
Remove-Item 'HKCU:\Software\WinCamMotion' -Recurse -ErrorAction SilentlyContinue
Remove-Item (Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'WinCam Motion.lnk') -ErrorAction SilentlyContinue
foreach ($folder in $to, (Join-Path $env:LOCALAPPDATA 'WinCamMotion')) {
    if (Test-Path $folder) { Remove-Item $folder -Recurse -Force }
}
Write-Host 'WinCam Motion has been removed.'

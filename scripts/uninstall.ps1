#Requires -RunAsAdministrator
# Removes MoleCam, its camera, its settings and its log.
$ErrorActionPreference = 'Stop'
$to = Join-Path $env:ProgramFiles 'MoleCam'
$exe = Join-Path $to 'MoleCam.exe'
$dll = Join-Path $to 'MoleCamSource.dll'

Get-Process MoleCam -ErrorAction SilentlyContinue | Where-Object Path -EQ $exe | Stop-Process -Force
if (Test-Path $exe) {
    $r = Start-Process $exe -ArgumentList '--unregister', '--quiet' -Wait -PassThru
    if ($r.ExitCode) { Write-Warning 'The camera could not be taken off the list. See %LOCALAPPDATA%\MoleCam\log.txt' }
}
if (Test-Path $dll) { Start-Process "$env:SystemRoot\System32\regsvr32.exe" -ArgumentList '/u', '/s', "`"$dll`"" -Wait }
Stop-Service FrameServerMonitor, FrameServer -Force -ErrorAction SilentlyContinue
Start-Sleep 1

Get-NetFirewallRule -DisplayName 'MoleCam: no network' -ErrorAction SilentlyContinue | Remove-NetFirewallRule
Remove-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' MoleCam -ErrorAction SilentlyContinue
Remove-Item 'HKCU:\Software\MoleCam' -Recurse -ErrorAction SilentlyContinue
Remove-Item (Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'MoleCam.lnk') -ErrorAction SilentlyContinue
foreach ($folder in $to, (Join-Path $env:LOCALAPPDATA 'MoleCam')) {
    if (Test-Path $folder) { Remove-Item $folder -Recurse -Force }
}
Write-Host 'MoleCam has been removed.'

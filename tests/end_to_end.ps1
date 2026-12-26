# Installs the package, then checks the camera through Windows itself. For throwaway machines only: it changes the computer.
param([Parameter(Mandatory)][string]$Package)
$ErrorActionPreference = 'Stop'
$to = Join-Path $env:ProgramFiles 'WinCam Motion'
$log = Join-Path $env:LOCALAPPDATA 'WinCamMotion\log.txt'

function Look($want) {
    & "$to\wcm-probe.exe" $want 5 | Out-Host
    if ($LASTEXITCODE) { throw "Expected the camera to show: $want" }
}
try {
    & (Join-Path $Package 'install.ps1') -NoStart
    New-Item 'HKCU:\Software\WinCamMotion' -Force | Out-Null; Set-ItemProperty 'HKCU:\Software\WinCamMotion' Blur 0 -Type DWord   # the colour bars must arrive untouched
    $app = Start-Process "$to\WinCamMotion.exe" '--test-pattern', '--quiet' -PassThru
    Start-Sleep 5
    if ($app.HasExited) { throw 'The app closed' }
    Write-Host '--- app running'; Look pattern
    Write-Host '--- app killed: the camera must stay, showing a card'
    Stop-Process $app -Force; Start-Sleep 1; Look card
    Write-Host '--- app back'
    $app = Start-Process "$to\WinCamMotion.exe" '--test-pattern', '--quiet' -PassThru; Start-Sleep 3; Look pattern
    Write-Host '--- in a browser'
    $edge = "${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe"
    node (Join-Path $PSScriptRoot 'browser_test.mjs') $edge | Out-Host
    if ($LASTEXITCODE) { throw 'The browser did not show the camera properly' }
    Write-Host '--- installing over the top'
    & (Join-Path $Package 'install.ps1') -NoStart; Look card
    Write-Host '--- a download with an extra file in it: the file is left out'
    $odd = Join-Path $env:TEMP 'WinCamMotion-odd'
    Copy-Item $Package $odd -Recurse
    Set-Content "$odd\winmm.dll" 'planted'
    & "$odd\install.ps1" -NoStart
    if (Test-Path "$to\winmm.dll") { throw 'A file that is not part of the app was installed' }
    Write-Host '--- a download with a changed DLL: refused, and what was installed still works'
    $before = (Get-FileHash "$to\WinCamMotionSource.dll").Hash
    Add-Content "$odd\WinCamMotionSource.dll" 'changed'
    $refused = $false
    try { & "$odd\install.ps1" -NoStart } catch { $refused = "$_" -match 'not the file that was built'; Write-Host "  $_" }
    if (-not $refused) { throw 'A changed DLL was installed' }
    if ((Get-FileHash "$to\WinCamMotionSource.dll").Hash -ne $before -or (Test-Path "$to (new)")) { throw 'The refused install left a mark' }
    Look card
} finally {
    if (Test-Path $log) { Get-Content $log | Out-Host }
}
& "$to\uninstall.ps1"
if (Test-Path $to) { throw 'Files were left behind' }
Write-Host 'End to end: passed'

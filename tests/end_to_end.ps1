# Installs MoleCam, then checks the camera through Windows itself. For throwaway machines only: it changes the computer.
param([Parameter(Mandatory)][string]$Setup, [Parameter(Mandatory)][string]$Build)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'setup.ps1')
Get-Probe $Build
$Setup = (Resolve-Path $Setup).Path
$to = Join-Path $env:ProgramFiles 'MoleCam'
$log = Join-Path $env:LOCALAPPDATA 'MoleCam\log.txt'

function Look($want) {
    & $probe $want 5 | Out-Host
    if ($LASTEXITCODE) { throw "Expected the camera to show: $want" }
}
function Get-Startup { (Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -ErrorAction SilentlyContinue).MoleCam }
try {
    Invoke-Setup $Setup
    if (Get-Startup) { throw 'A silent install made MoleCam start with Windows without asking' }
    if (@(Get-NetFirewallRule | Where-Object DisplayName -Match 'MoleCam')) { throw 'Installing changed the firewall' }
    New-Item 'HKCU:\Software\MoleCam' -Force | Out-Null; Set-ItemProperty 'HKCU:\Software\MoleCam' Blur 0 -Type DWord   # the colour bars must arrive untouched
    $app = Start-Process "$to\MoleCam.exe" '--test-pattern', '--quiet' -PassThru
    Start-Sleep 5
    if ($app.HasExited) { throw 'The app closed' }
    Write-Host '--- app running'; Look pattern
    Write-Host '--- app killed: the camera must stay, showing a card'
    Stop-Process $app -Force; Start-Sleep 1; Look card
    Write-Host '--- app back'
    $app = Start-Process "$to\MoleCam.exe" '--test-pattern', '--quiet' -PassThru; Start-Sleep 3; Look pattern
    Write-Host '--- in a browser'
    $edge = "${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe"
    node (Join-Path $PSScriptRoot 'browser_test.mjs') $edge | Out-Host
    if ($LASTEXITCODE) { throw 'The browser did not show the camera properly' }
    Write-Host '--- installing over the top of an older version, while it runs'
    foreach ($name in 'molecam-probe.exe', 'concrt140.dll') { Set-Content "$to\$name" 'from an older version' }
    Invoke-Setup $Setup; Look card   # Invoke-Setup sees that those two are gone
    if ((Get-Content $log)[-1] -notmatch '  Closed$') { throw 'Setup ended the app by force' }
    Write-Host '--- a damaged download: refused, and a good one puts it right'
    $bad = Join-Path $env:TEMP 'MoleCam-damaged.exe'
    $bytes = [IO.File]::ReadAllBytes($Setup)
    for ($i = [int]($bytes.Length / 2); $i -lt $bytes.Length / 2 + 4096; $i++) { $bytes[$i] = $bytes[$i] -bxor 255 }
    [IO.File]::WriteAllBytes($bad, $bytes)
    $refused = $false
    try { Invoke-Setup $bad } catch { $refused = $true; Write-Host "  $_" }
    if (-not $refused) { throw 'A damaged download was installed' }
    Invoke-Setup $Setup; Look card
    Write-Host '--- removing it'
    $there = @(Get-Leftovers); Write-Host "  there before: $($there -join ', ')"
    foreach ($thing in 'the program', 'the log', 'the settings', 'the camera registration', 'the entry in Settings', 'the Start menu entry', "the camera in Windows' list") {
        if ($there -notcontains $thing) { throw "The check for leftovers cannot see $thing" }
    }
} finally {
    if (Test-Path $log) { Get-Content $log | Out-Host }
}
Uninstall-MoleCam
$left = @(Get-Leftovers)
if ($left) { throw "Left behind: $($left -join ', ')" }
Write-Host '--- nothing left behind'

# The box is ticked from the start, and a silent install needs to be told that it counts. Nobody can look at the box itself here.
Invoke-Setup $Setup '/STARTWITHWINDOWS'
if ((Get-Startup) -ne "`"$to\MoleCam.exe`"") { throw "MoleCam does not start with Windows: $(Get-Startup)" }
Remove-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' MoleCam   # as its settings do
Invoke-Setup $Setup '/STARTWITHWINDOWS'
if (Get-Startup) { throw 'Installing over the top turned it on again, after it was turned off' }
Uninstall-MoleCam
Invoke-Setup $Setup '/STARTWITHWINDOWS', '/TASKS='
if (Get-Startup) { throw 'It starts with Windows although the box was not ticked' }
Invoke-Setup $Setup
Uninstall-MoleCam
Invoke-Setup $Setup '/STARTWITHWINDOWS'
if (-not (Get-Startup)) { throw 'The box is not ticked from the start' }
Uninstall-MoleCam
$left = @(Get-Leftovers)
if ($left) { throw "Left behind: $($left -join ', ')" }
Write-Host '--- starting with Windows: as chosen, and gone with MoleCam'
Write-Host 'End to end: passed'
exit 0   # not the exit code of the last look for the camera, which rightly found nothing

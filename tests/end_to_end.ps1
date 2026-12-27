# Installs MoleCam, then checks the camera through Windows itself. For throwaway machines only: it changes the computer.
param([Parameter(Mandatory)][string]$Setup)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'setup.ps1')
$Setup = (Resolve-Path $Setup).Path
$to = Join-Path $env:ProgramFiles 'MoleCam'
$log = Join-Path $env:LOCALAPPDATA 'MoleCam\log.txt'

function Look($want) {
    & "$to\molecam-probe.exe" $want 5 | Out-Host
    if ($LASTEXITCODE) { throw "Expected the camera to show: $want" }
}
try {
    Invoke-Setup $Setup
    if (@(Get-Leftovers) -contains 'the firewall rule') { throw 'Installing changed the firewall' }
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
    Write-Host '--- installing over the top of a version that added a firewall rule'
    New-NetFirewallRule -DisplayName 'MoleCam: no network' -Direction Outbound -Action Block -Program "$to\MoleCam.exe" | Out-Null
    if (@(Get-Leftovers) -notcontains 'the firewall rule') { throw 'The check for leftovers cannot see the firewall rule' }
    Invoke-Setup $Setup; Look card
    if (@(Get-Leftovers) -contains 'the firewall rule') { throw 'The old firewall rule is still there' }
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
Write-Host 'End to end: passed'
exit 0   # not the exit code of the last look for the camera, which rightly found nothing

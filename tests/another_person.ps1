# Windows keeps a camera and settings for each person. Uses MoleCam as somebody who is not an administrator, has an administrator uninstall it, and
# checks that nothing of theirs is left. For throwaway machines only: it adds a person to the computer.
param([Parameter(Mandatory)][string]$Setup, [Parameter(Mandatory)][string]$Build)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'setup.ps1')
Get-Probe $Build
$Setup = (Resolve-Path $Setup).Path
$to = Join-Path $env:ProgramFiles 'MoleCam'; $public = 'C:\Users\Public'
$failed = [Collections.Generic.List[string]]::new()
function Check($what, $ok) { if ($ok) { Write-Host "  ok      $what" } else { Write-Host "  FAILED  $what"; $failed.Add($what) } }
function Install {   # as the Microsoft Store would, with what it is told to use
    $p = Start-Process $Setup '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/RESTARTEXITCODE=3010' -Wait -PassThru
    if ($p.ExitCode) { throw "Setup returned $($p.ExitCode)" }
}

$secret = ConvertTo-SecureString "$([guid]::NewGuid())aA1!" -AsPlainText -Force
New-LocalUser standard -Password $secret | Out-Null
Add-LocalGroupMember Users standard -ErrorAction SilentlyContinue
$folder = $null   # theirs, once Windows has made it
$login = [pscredential]::new("$env:COMPUTERNAME\standard", $secret); $sid = (Get-LocalUser standard).SID.Value
Copy-Item (Split-Path $probe) "$public\probe" -Recurse -Force
function As($file, [string[]]$with, [switch]$Leave) {
    # Otherwise it would start with this script's idea of where its folders are, which is the administrator's
    $places = if ($folder) { @{ USERPROFILE = $folder; APPDATA = "$folder\AppData\Roaming"; LOCALAPPDATA = "$folder\AppData\Local"; USERNAME = 'standard' } } else { @{} }
    $p = Start-Process $file $with -Credential $login -WorkingDirectory $public -LoadUserProfile -PassThru -Environment $places
    if ($Leave) { return $p }
    if (-not $p.WaitForExit(90000)) { $p.Kill(); throw "$file did not end" }
    $p.ExitCode
}
function Look([string]$for, [int]$seconds) {
    $file = "$public\$([guid]::NewGuid()).txt"
    [void](As cmd.exe '/c', "$public\probe\molecam-probe.exe `"$for`" $seconds > $file 2>&1")
    $said = Get-Content $file -Raw; Write-Host "         $("$said".Trim() -replace '\s+', ' ')"; "$said"
}
# What is theirs, and is there now
function Theirs {
    $hive = "Registry::HKEY_USERS\$sid"
    if (Test-Path "$hive\Software\MoleCam") { 'settings' }
    if ((Get-ItemProperty "$hive\Software\Microsoft\Windows\CurrentVersion\Run" -ErrorAction SilentlyContinue).MoleCam) { 'starting with Windows' }
    if (Test-Path "$folder\AppData\Local\MoleCam") { 'log' }
    if ((Look '' 2) -match 'Camera: MoleCam') { 'camera' }
}
function Use {
    $app = As "$to\MoleCam.exe" '--test-pattern', '--quiet' -Leave; Start-Sleep 6
    [void](As reg.exe 'add', 'HKCU\Software\Microsoft\Windows\CurrentVersion\Run', '/v', 'MoleCam', '/d', 'MoleCam.exe', '/f')
    Check 'they can use it, and see its picture' ((Look 'pattern' 5) -match 'showing: pattern')
    $there = @(Theirs); Check "and this test can see what is theirs: $($there -join ', ')" ($there.Count -eq 4)
    $app
}
try {
    # Settings > Privacy > Camera, for them. It also keeps their part of the registry loaded, which the checks read.
    $stay = As cmd.exe '/c', 'ping -n 900 127.0.0.1 > nul' -Leave
    foreach ($k in 'webcam', 'webcam\NonPackaged') { [void](As reg.exe 'add', "HKCU\Software\Microsoft\Windows\CurrentVersion\CapabilityAccessManager\ConsentStore\$k", '/v', 'Value', '/d', 'Allow', '/f') }
    Restart-Service camsvc -Force; Start-Sleep 2
    $folder = (Get-ItemProperty "HKLM:\Software\Microsoft\Windows NT\CurrentVersion\ProfileList\$sid").ProfileImagePath

    Write-Host "`n=== An administrator uninstalls it while they use it"
    Install; $app = Use
    Start-Process "$to\unins000.exe" '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -Wait; Wait-Uninstalled
    $left = @(Theirs); Check "nothing of theirs is left $($left -join ', ')" (-not $left)
    $left = @(Get-Leftovers); Check "nor of the administrator's $($left -join ', ')" (-not $left)

    Write-Host "`n=== They choose Uninstall in Settings, with MoleCam closed, and an administrator allows it"
    Install; $app = Use; Stop-Process $app -Force; Start-Sleep 1
    # Nobody is here to type the administrator's password, so the updater for the tests waits for an uninstaller that this script starts
    Copy-Item (Join-Path $Build 'MoleCamUpdateTest.exe') "$to\MoleCamUpdate.exe" -Force
    $helper = As "$to\MoleCamUpdate.exe" 'uninstall', 'started' -Leave; Start-Sleep 2
    Check 'the helper waits' (-not $helper.HasExited)
    Check 'and has taken nothing away yet' (@(Theirs).Count -eq 4)
    Start-Process "$to\unins000.exe" '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -Wait; Wait-Uninstalled
    $left = @(Theirs); Check "nothing of theirs is left $($left -join ', ')" (-not $left)
    $left = @(Get-Leftovers); Check "nor of the administrator's $($left -join ', ')" (-not $left)

    Write-Host "`n=== An administrator's password is typed to update it"
    Install; $app = Use; Stop-Process $app -Force; Start-Sleep 1   # which Setup would have closed
    Copy-Item (Join-Path $Build 'MoleCamUpdateTest.exe') "$to\MoleCamUpdate.exe" -Force
    function Whose { "$((Get-Process MoleCam -IncludeUserName -ErrorAction SilentlyContinue).UserName)" }
    $code = As "$to\MoleCamUpdate.exe" 'back', '0', '99.0.0'; Start-Sleep 6
    Check "after it, MoleCam opens as the person who uses it: $(Whose)" ($code -eq 0 -and (Whose) -match '\\standard$')
    Get-Process MoleCam | Stop-Process -Force; Start-Sleep 1
    $code = As "$to\MoleCamUpdate.exe" 'back', '7', '99.0.0'; Start-Sleep 6
    Check "and if it did not finish: $(Whose)" ($code -eq 7 -and (Whose) -match '\\standard$')
    Check 'it says so to them' ((Get-Content "$folder\AppData\Local\MoleCam\log.txt" -Raw) -match 'The update to 99\.0\.0 did not finish')
    Start-Process "$to\unins000.exe" '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -Wait; Wait-Uninstalled
    $left = @(Theirs); Check "nothing of theirs is left $($left -join ', ')" (-not $left)
    $left = @(Get-Leftovers); Check "nor of the administrator's $($left -join ', ')" (-not $left)

    Write-Host "`n=== The administrator says no"
    Install; $app = Use; Stop-Process $app -Force; Start-Sleep 1
    Copy-Item (Join-Path $Build 'MoleCamUpdateTest.exe') "$to\MoleCamUpdate.exe" -Force
    $code = As "$to\MoleCamUpdate.exe" 'uninstall', 'started'   # nobody uninstalls anything
    Check "the helper gives up by itself ($code)" ($code -eq 0)
    Check 'and everything is still there' (@(Theirs).Count -eq 4 -and (Test-Path "$to\MoleCam.exe"))
    Check '--forget by hand' ((As "$to\MoleCam.exe" '--forget') -eq 0)
    $left = @(Theirs); Check "takes it all away $($left -join ', ')" (-not $left)
    Uninstall-MoleCam
    $left = @(Get-Leftovers); Check "nothing is left $($left -join ', ')" (-not $left)
} catch {
    $failed.Add("stopped by an error: $_"); Write-Host $_ $_.ScriptStackTrace
} finally {
    Get-Process MoleCam, MoleCamUpdate, molecam-probe -ErrorAction SilentlyContinue | Stop-Process -Force
    if ($stay) { Stop-Process $stay -Force -ErrorAction SilentlyContinue }
}
if ($failed.Count) { Write-Host "`n$($failed.Count) FAILED:"; $failed | ForEach-Object { Write-Host "  $_" }; exit 1 }
Write-Host "`nAnother person: passed"
exit 0

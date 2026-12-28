# Uses the app and the updater, built with the memory checker, and fails if it finds anything. For throwaway machines only.
#   -Build is the ordinary build, for the fake webcam. -Checked is the one made with -DMOLECAM_CHECK_MEMORY=ON.
# The camera DLL is not swapped here, because Windows' camera service would have to load the checker too. ctest checks that one.
param([Parameter(Mandatory)][string]$Setup, [Parameter(Mandatory)][string]$Newer, [Parameter(Mandatory)][string]$Build, [Parameter(Mandatory)][string]$Checked)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'setup.ps1')
$to = Join-Path $env:ProgramFiles 'MoleCam'; $log = Join-Path $env:LOCALAPPDATA 'MoleCam\log.txt'
$lab = 'C:\MoleCamTest'; $key = 'HKLM:\Software\MoleCamTest'
$reports = 'C:\MoleCamMemory'   # as in memory_options.cpp
$failed = [Collections.Generic.List[string]]::new()
Add-Type -Namespace T -Name Win -MemberDefinition @'
[DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t);
[DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr w, uint m, IntPtr a, IntPtr b);
'@
function Check($what, [bool]$ok) { Write-Host ("  {0}  {1}" -f ($ok ? 'ok    ' : 'FAILED'), $what); if (-not $ok) { $failed.Add($what) } }
function Until($seconds, [scriptblock]$test) {
    $end = (Get-Date).AddSeconds($seconds)
    do { if (& $test) { return $true }; Start-Sleep -Milliseconds 200 } while ((Get-Date) -lt $end)
    return $false
}
function Tray { [T.Win]::FindWindowW('MoleCamTray', [NullString]::Value) }
function Dialog { [T.Win]::FindWindowW('#32770', 'MoleCam settings') }
function Menu($id) { [void][T.Win]::PostMessageW((Tray), 0x111, $id, 0) }
function Logged($what) { [bool]((Get-Content $log -ErrorAction SilentlyContinue) -match $what) }
function Set-Fake($name, $value) { if (-not (Test-Path $key)) { New-Item $key | Out-Null }; Set-ItemProperty $key $name $value -Type DWord }
function Fake($what, $name) { & "$lab\fake_webcam.exe" $what $name; if ($LASTEXITCODE) { throw "Could not $what $name" } }
function Seen { $l = @(Get-Content "$lab\watch.txt" -ErrorAction SilentlyContinue) -match '^ *[\d.]+s '; if ($l) { $l[-1] -replace '^ *[\d.]+s ', '' } else { '' } }
function Expect($want, $seconds) { $ok = Until $seconds { (Seen) -like "$want*" }; Check "$want$($ok ? '' : ", but it shows '$(Seen)'")" $ok }
function Watch { Start-Process "$to\molecam-probe.exe" 'watch', '3600' -RedirectStandardOutput "$lab\watch.txt" -PassThru -WindowStyle Hidden }
function Open-App {
    $p = Start-Process "$to\MoleCam.exe" '--quiet' -PassThru; $null = $p.Handle
    if (-not (Until 60 { $p.HasExited -or (Tray) -ne 0 }) -or $p.HasExited) { throw "The app did not start ($($p.ExitCode))" }
    Check 'the effects load' (Until 60 { Logged 'Effects ready' })
    return $p
}
function Close-App($p) { Menu 102; [void]$p.WaitForExit(20000); Check "it closes properly (exit code $($p.ExitCode))" ($p.HasExited -and $p.ExitCode -eq 0) }

Remove-Item $reports -Recurse -Force -ErrorAction SilentlyContinue; New-Item $reports -ItemType Directory | Out-Null
Write-Host '=== Is the checker on?'
& "$Checked\memory_canary.exe" | Out-Host
Check 'a mistake made on purpose is reported' ($LASTEXITCODE -eq 86 -and (Get-Content "$reports\*" -Raw) -match 'heap-buffer-overflow')
Remove-Item "$reports\*"

try {
    Write-Host '=== The app'
    New-Item -ItemType Directory -Force $lab | Out-Null
    icacls $lab /grant '*S-1-5-19:(OI)(CI)M' '*S-1-5-32-545:(OI)(CI)M' | Out-Null
    Copy-Item "$Build\FakeWebcam.dll", "$Build\fake_webcam.exe" $lab
    & "$Build\make_picture.exe" "$PSScriptRoot\pictures" thumb_up "$lab\person.nv12"
    $r = Start-Process regsvr32.exe '/s', "$lab\FakeWebcam.dll" -Wait -PassThru; if ($r.ExitCode) { throw 'The fake webcam would not register' }
    Invoke-Setup (Resolve-Path $Setup).Path
    Get-Process MoleCam -ErrorAction SilentlyContinue | Stop-Process -Force; Start-Sleep 1
    Copy-Item "$Checked\MoleCam.exe", "$Checked\MoleCamUpdate.exe", "$Checked\clang_rt.asan_dynamic-x86_64.dll" $to -Force
    New-Item 'HKCU:\Software\MoleCam' -Force | Out-Null; Set-ItemProperty 'HKCU:\Software\MoleCam' Blur 0 -Type DWord
    Set-Fake Shape 0; Set-Fake Fault 0; Fake add 'Test Webcam A'; Start-Sleep 8

    $app = Open-App; $watch = Watch; Expect 'pattern' 20
    Menu 100; Expect 'card: VIDEO PAUSED' 10; Menu 100; Expect 'pattern' 20
    Set-Fake Fault 1; Expect 'card: CAMERA STOPPED' 15; Set-Fake Fault 0; Expect 'pattern' 30
    Fake remove 'Test Webcam A'; Expect 'card: NO CAMERA' 20
    Fake add 'Test Webcam B'; Expect 'pattern' 30
    Menu 123; Check 'the settings window opens' (Until 10 { (Dialog) -ne 0 })
    Menu 120; Menu 120; Menu 101; Menu 101; Menu 122   # look daily, start with Windows, and look for an update now
    Start-Sleep 15
    Stop-Process $watch; Start-Sleep 2
    Close-App $app

    Set-Fake Shape 3; Fake remove 'Test Webcam B'; Fake add 'Test Webcam A'; Start-Sleep 8
    $app = Open-App; $watch = Watch; Expect 'live' 30
    Menu 104; Check 'a thumbs up is seen' (Until 30 { Logged 'Confetti, hearts or applause' })
    Menu 103; Start-Sleep 5                                        # blur
    Menu 152; Menu 141; Check 'the room is learned' (Until 120 { Logged 'Room learned' })
    foreach ($id in 142, 143, 144, 145) { Menu $id; Menu 110; Start-Sleep 6; Menu 110; Start-Sleep 5 }   # each way out of the room, and back
    foreach ($id in 110, 110, 151, 110, 110, 150, 110) { Menu $id; Start-Sleep 5 }   # gone and back: the room, the mole, and black
    Expect 'black' 10; Menu 112; Expect 'live' 15
    foreach ($id in 111, 113, 114, 124, 111, 112) { Menu $id; Start-Sleep 2 }             # freeze, confetti, hearts and applause
    Stop-Process $watch; Start-Sleep 2; $watch = Watch; Expect 'live' 20
    Menu 123; Start-Sleep 2
    Close-App $app                                                 # mid-call, with its settings open
    Stop-Process $watch
} catch {
    $failed.Add("stopped by an error: $_"); Write-Host $_ $_.ScriptStackTrace
} finally {
    Get-Process molecam-probe, MoleCam -ErrorAction SilentlyContinue | Stop-Process -Force
    foreach ($name in 'A', 'B') { & "$lab\fake_webcam.exe" remove "Test Webcam $name" | Out-Null }
    if (Test-Path $log) { Write-Host '=== App log'; Get-Content $log | Out-Host }
}
Uninstall-MoleCam   # which runs the checked app once more, so the checker's own file must outlast it
Remove-Item $to -Recurse -Force -ErrorAction SilentlyContinue

Write-Host '=== The updater'
try { & (Join-Path $PSScriptRoot 'update.ps1') $Setup $Newer 99.0.0 $Build -Checked $Checked } catch { $failed.Add("updating: $_"); Write-Host $_ }

Write-Host '=== What the checker found'
$found = @(Get-ChildItem $reports -File); $found | Get-Content | Out-Host
Check 'nothing' (-not $found)
if ($failed.Count) { Write-Host "`n$($failed.Count) FAILED:"; $failed | ForEach-Object { Write-Host "  $_" }; exit 1 }
Write-Host "`nNo mistakes with memory were found"
exit 0

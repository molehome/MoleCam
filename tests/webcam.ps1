# Puts MoleCam through a rough day with fake webcams. For throwaway machines only: it changes the computer.
param([Parameter(Mandatory)][string]$Setup, [Parameter(Mandatory)][string]$Build, [int]$SoakMinutes = 3)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'setup.ps1')
$Setup = (Resolve-Path $Setup).Path
$to = Join-Path $env:ProgramFiles 'MoleCam'
$log = Join-Path $env:LOCALAPPDATA 'MoleCam\log.txt'
$lab = 'C:\MoleCamTest'
$key = 'HKLM:\Software\MoleCamTest'
$failed = [Collections.Generic.List[string]]::new()
$script:watch = $null

Add-Type -Namespace T -Name Win -MemberDefinition @'
[DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t);
[DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr w, uint m, IntPtr a, IntPtr b);
[DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr w);
[DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr w, int id);
[DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr w, IntPtr after, int x, int y, int cx, int cy, uint flags);
[DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr w, IntPtr dc, uint flags);
[DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr w, uint m, IntPtr a, System.Text.StringBuilder b);
[DllImport("user32.dll")] public static extern bool RegisterHotKey(IntPtr w, int id, uint mods, uint key);
[DllImport("user32.dll")] public static extern bool UnregisterHotKey(IntPtr w, int id);
[StructLayout(LayoutKind.Sequential)] public struct Rect { public int L, T, R, B; }
[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr w, out Rect r);
'@
function Step($text) { Write-Host "`n=== $text" }
function Check($what, [bool]$ok) { Write-Host ("  {0}  {1}" -f ($ok ? 'ok    ' : 'FAILED'), $what); if (-not $ok) { $failed.Add($what) } }
function Until($seconds, [scriptblock]$test) {
    $end = (Get-Date).AddSeconds($seconds)
    do { if (& $test) { return $true }; Start-Sleep -Milliseconds 100 } while ((Get-Date) -lt $end)
    return $false
}
function Set-Fake($name, $value) { if (-not (Test-Path $key)) { New-Item $key | Out-Null }; Set-ItemProperty $key $name $value -Type DWord }
function Plug($name)   { & "$lab\fake_webcam.exe" add $name;    if ($LASTEXITCODE) { throw "Could not plug in $name" } }
function Unplug($name) { & "$lab\fake_webcam.exe" remove $name; if ($LASTEXITCODE) { throw "Could not unplug $name" } }
function App { Get-Process MoleCam -ErrorAction SilentlyContinue }
# As an ordinary user would run it, without administrator rights.
function Start-App {
    runas /trustlevel:0x20000 "`"$to\MoleCam.exe`" --quiet" | Out-Null
    if (-not (Until 10 { [T.Win]::FindWindowW('MoleCamTray', [NullString]::Value) -ne 0 })) { throw 'The app did not start' }
}
function Send($message, $a, $b) { [void][T.Win]::PostMessageW([T.Win]::FindWindowW('MoleCamTray', [NullString]::Value), $message, $a, $b) }
function Menu($id) { Send 0x111 $id 0 }                    # asks for something, as the menu, a shortcut or the settings window does
function Open-Menu { Send 0x8001 0 0x7B; Start-Sleep 2 }   # right-click on the icon
function Close-Menu { Send 0x1F 0 0; Start-Sleep -Milliseconds 300 }
function Dialog { [T.Win]::FindWindowW('#32770', 'MoleCam settings') }
function Click($id, $what = 0) { [void][T.Win]::PostMessageW((Dialog), 0x111, ($what -shl 16) -bor $id, 0) }   # what a control there sends
function Pick-Webcam($n) { [void][T.Win]::PostMessageW([T.Win]::GetDlgItem((Dialog), 1000), 0x14E, $n, 0); Click 1000 1 }
function Says($id) { $t = [Text.StringBuilder]::new(256); [void][T.Win]::SendMessageW([T.Win]::GetDlgItem((Dialog), $id), 0xD, 256, $t); "$t" }
function Setting($name) { (Get-ItemProperty 'HKCU:\Software\MoleCam').$name }
function Picture($window, $file) {   # of the window itself, whatever is in front of it
    try {
        Add-Type -AssemblyName System.Drawing
        $r = [T.Win+Rect]::new(); [void][T.Win]::GetWindowRect($window, [ref]$r)
        $shot = [Drawing.Bitmap]::new($r.R - $r.L, $r.B - $r.T); $g = [Drawing.Graphics]::FromImage($shot); $dc = $g.GetHdc()
        [void][T.Win]::PrintWindow($window, $dc, 2); $g.ReleaseHdc($dc); $shot.Save($file)
    } catch { Write-Host "  (no picture: $_)" }
}
function Look($want, $seconds = 4) {
    $out = & "$to\molecam-probe.exe" $want $seconds; $ok = $LASTEXITCODE -eq 0
    Write-Host "         $out"; Check "shows $want" $ok
    return "$out"
}
function Lit { Test-Path "$lab\light" }

# A viewer that stays open through what follows, like a long call.
function Start-Watch { $script:watch = Start-Process "$to\molecam-probe.exe" 'watch', '3600' -RedirectStandardOutput "$lab\watch.txt" -PassThru -WindowStyle Hidden }
function Seen { $l = @(Get-Content "$lab\watch.txt" -ErrorAction SilentlyContinue) | Where-Object { $_ -match '^ *[\d.]+s ' }; if ($l) { (@($l)[-1] -replace '^ *[\d.]+s ', '') } else { '' } }
function Expect($want, $seconds) {
    $t = Get-Date; $ok = Until $seconds { (Seen) -like "$want*" }
    Check ("{0} after {1:n1}s (allowed {2}s){3}" -f $want, ((Get-Date) - $t).TotalSeconds, $seconds, ($ok ? '' : ", but it shows '$(Seen)'")) $ok
}

# Has Windows write down every connection that any program makes, listens for, or tries to, from here to the end.
$began = Get-Date
auditpol /set '/subcategory:{0CCE9226-69AE-11D9-BED3-505054503030}' /success:enable /failure:enable | Out-Host
wevtutil sl Security /ms:419430400
function Get-Connections($program) {   # each as: address:port
    $wanted = '\\molecam\\' + [regex]::Escape($program) + '$'
    Get-WinEvent -FilterHashtable @{ LogName = 'Security'; Id = 5154, 5155, 5156, 5157, 5158, 5159; StartTime = $began } -ErrorAction SilentlyContinue |
        Where-Object { "$($_.Properties[1].Value)" -match $wanted } | ForEach-Object { "$($_.Id) $(@($_.Properties)[2..6].Value -join ' ')" }
}

try {
    Step 'Install, and plug in a fake webcam'
    New-Item -ItemType Directory -Force $lab | Out-Null
    icacls $lab /grant '*S-1-5-19:(OI)(CI)M' '*S-1-5-32-545:(OI)(CI)M' | Out-Null
    Copy-Item "$Build\FakeWebcam.dll", "$Build\fake_webcam.exe" $lab
    & "$Build\make_picture.exe" "$PSScriptRoot\pictures" thumb_up "$lab\person.nv12"
    $r = Start-Process regsvr32.exe '/s', "$lab\FakeWebcam.dll" -Wait -PassThru; if ($r.ExitCode) { throw 'The fake webcam would not register' }
    Invoke-Setup $Setup
    New-Item 'HKCU:\Software\MoleCam' -Force | Out-Null; Set-ItemProperty 'HKCU:\Software\MoleCam' Blur 0 -Type DWord   # the colour bars must arrive untouched
    runas /trustlevel:0x20000 "cmd /c whoami /groups > $lab\who.txt" | Out-Null; Start-Sleep 1
    Check 'the app will run without administrator rights' ((Get-Content "$lab\who.txt" -Raw) -match 'Administrators\s.*deny only')

    Step 'No webcam at all'
    Start-App
    Look 'card: NO CAMERA' | Out-Null
    Start-Watch; Start-Sleep 6; Stop-Process -Id $watch.Id
    Check 'the card does not flicker while the app keeps trying' (@((Get-Content "$lab\watch.txt") -match 'black').Count -le 1 -and (Seen) -like 'card: NO CAMERA*')
    Start-Sleep 1

    Step 'Different kinds of webcam'
    foreach ($kind in @(0, 'pattern', 'NV12 and YUY2, best mode not listed first'), @(1, 'pattern', 'YUY2 only, 720p'), @(2, 'boxed', '4:3')) {
        Write-Host "  $($kind[2])"
        Set-Fake Shape $kind[0]; Plug 'Test Webcam A'; Start-Sleep 8   # Windows is slow to open a camera that has only just appeared
        $line = Look $kind[1] 6
        if ($kind[0] -eq 0) {
            Check 'uses the 1080p mode, not the first one' (((Get-Content $log) -match 'Using "')[-1] -match '1920x1080')
            Check 'at least 28 pictures a second' ([double]($line -replace '.*, ([\d.]+) pictures.*', '$1') -ge 28)
            Check 'typical delay under 80 ms' ($line -match 'delay (\d+) ms' -and [int]$Matches[1] -lt 80)
        }
        Check 'webcam light goes off afterwards' (Until 5 { -not (Lit) })
        Unplug 'Test Webcam A'
    }

    Step 'One long call'
    Set-Fake Shape 0; Plug 'Test Webcam A'; Start-Sleep 8
    Start-Watch; Expect 'pattern' 8
    Check 'webcam light is on' (Lit)
    Menu 100;                  Expect 'card: VIDEO PAUSED' 3; Check 'webcam light goes off when paused' (Until 3 { -not (Lit) })
    Menu 100;                  Expect 'pattern' 5
    1..9 | ForEach-Object { Menu 100; Start-Sleep -Milliseconds 120 };  Expect 'card: VIDEO PAUSED' 5
    Menu 100;                  Expect 'pattern' 5
    Set-Fake Fault 1;          Expect 'card: CAMERA STOPPED' 4      # the webcam freezes
    Start-Sleep 6
    Set-Fake Fault 0;          Expect 'pattern' 12
    Unplug 'Test Webcam A';    Expect 'card' 6
    Expect 'card: NO CAMERA' 8
    Plug 'Test Webcam A';      Expect 'pattern' 12
    Stop-Process -Id (App).Id -Force; Expect 'card: MOLECAM IS NOT RUNNING' 3
    Start-App;                 Expect 'pattern' 8
    runas /trustlevel:0x20000 "`"$to\MoleCam.exe`" --quiet" | Out-Null; Start-Sleep 3
    Check 'starting it twice leaves one running' (@(App).Count -eq 1); Expect 'pattern' 2

    Step 'Choosing another webcam, mid-call'
    Plug 'Test Webcam B'
    Open-Menu; Picture ([T.Win]::FindWindowW('#32768', [NullString]::Value)) "$PWD\menu.png"; Close-Menu
    Menu 123; Check 'the settings window opens' (Until 3 { $d = Dialog; $d -ne 0 -and [T.Win]::IsWindowVisible($d) })
    Start-Sleep 1; Picture (Dialog) "$PWD\settings.png"
    $before = (Get-Content $log).Count
    Pick-Webcam 2              # the second webcam in the list
    Check 'the app switches' (Until 6 { (Get-Content $log | Select-Object -Skip $before) -match 'Using "Test Webcam [AB]' })
    Expect 'pattern' 5
    $chosen = (Get-ItemProperty 'HKCU:\Software\MoleCam').Camera
    Check 'the choice is remembered' ([bool]$chosen)
    Write-Host '  unplug the chosen one: it should fall back to the other'
    $name = ((Get-Content $log) -match 'Using "')[-1] -replace '.*Using "(Test Webcam .).*', '$1'
    $other = $name -eq 'Test Webcam A' ? 'Test Webcam B' : 'Test Webcam A'
    Unplug $name
    Check "falls back to $other" (Until 10 { ((Get-Content $log) -match 'Using "')[-1] -match $other }); Expect 'pattern' 5
    Pick-Webcam 0
    Check 'back to automatic' (Until 3 { -not (Get-ItemProperty 'HKCU:\Software\MoleCam').Camera })
    Menu 101; Check 'start with Windows, on'  (Until 3 { (Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -ErrorAction SilentlyContinue).MoleCam })
    Menu 101; Check 'start with Windows, off' (Until 3 { -not (Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -ErrorAction SilentlyContinue).MoleCam })

    Step 'The settings window, left open during a call'
    $window = Dialog; Menu 123; Start-Sleep 1; Check 'asking again does not open a second one' ((Dialog) -eq $window)
    Click 116; Check 'the mole, chosen'               (Until 3 { (Setting 'Mole') -eq 1 })
    Click 116; Start-Sleep 1; Check 'and still chosen when picked again' ((Setting 'Mole') -eq 1)
    Click 118; Check 'the empty room instead'         (Until 3 { (Setting 'Room') -eq 1 -and (Setting 'Mole') -eq 0 })
    Click 119; Check 'and back to black'              (Until 3 { (Setting 'Room') -eq 0 -and (Setting 'Mole') -eq 0 })
    [void][T.Win]::SetWindowPos($window, 0, 40, 30, 0, 0, 5)   # moved, not resized
    Start-Sleep 2; $at = [T.Win+Rect]::new(); [void][T.Win]::GetWindowRect($window, [ref]$at)
    Check 'it stays where it is put' ($at.L -eq 40 -and $at.T -eq 30)
    Click 106; Check 'clapping, turned off by itself' (Until 3 { (Setting 'Applause') -eq 0 }); Click 106; Check 'and on again' (Until 3 { (Setting 'Applause') -eq 1 })
    Click 122; Check 'Look now says what came of it'  (Until 40 { (Says 201) -match 'newest version|is available|ready after|Could not check' }); Write-Host "         $((Says 201) -replace '\s+', ' ')"
    Menu 100; Expect 'card: VIDEO PAUSED' 3; Menu 100; Expect 'pattern' 5
    Click 2; Check 'Close closes it' (Until 3 { (Dialog) -eq 0 }); Start-Sleep 1; Check 'and leaves MoleCam running' ([bool](App)); Expect 'pattern' 1
    Menu 123; [void](Until 3 { (Dialog) -ne 0 })

    Step 'The shortcut, when it is needed most'
    Check 'the settings window says it works' (Until 5 { (Says 202) -match '^Ctrl' })
    Stop-Process -Id $watch.Id; Click 2; Menu 102; [void](Until 5 { -not (App) })
    # Another app has it. This is that app.
    Check 'taken by another app' ([T.Win]::RegisterHotKey(0, 1, 0x4007, 0x56))
    Start-App; Menu 123; Check 'the settings window says so' (Until 5 { (Says 202) -match 'another app' })
    Picture (Dialog) "$PWD\settings-shortcut.png"
    [void][T.Win]::UnregisterHotKey(0, 1)
    Check 'it is taken back as soon as it is free'    (Until 8 { (Says 202) -match '^Ctrl' })
    Click 2; Menu 102; [void](Until 5 { -not (App) })
    # The effects are broken, and blur is off
    Rename-Item "$to\models" 'hidden'
    try {
        Start-App; Start-Watch; Expect 'pattern' 8
        Check 'the effects did not load' ([bool]((Get-Content $log) -match 'Effects are off'))
        Send 0x312 110 0; Expect 'black' 0.5
        Stop-Process -Id $watch.Id; Start-Sleep 2; Start-Watch; Expect 'black' 5
        Check 'and black it stays in the next call' (-not ((Get-Content "$lab\watch.txt") -match 'pattern|live'))
        Send 0x312 110 0; Expect 'pattern' 3
        Menu 102; [void](Until 5 { -not (App) })
    } finally { Rename-Item "$to\hidden" 'models' }
    Stop-Process -Id $watch.Id; Start-Sleep 2

    Step 'Another program goes for the pictures, without asking Windows for the camera'
    Start-App; Start-Sleep 2
    $why = try { $p = [IO.Pipes.NamedPipeClientStream]::new('.', 'MoleCam.Frames.v1', [IO.Pipes.PipeDirection]::In); $p.Connect(2000); 'let in' } catch { "$_" } finally { if ($p) { $p.Dispose() } }
    Write-Host "         $why"; Check 'refused' ($why -match 'denied'); Check 'and the webcam stays off' (-not (Lit))
    Start-Watch; Expect 'pattern' 8; Menu 123; [void](Until 3 { (Dialog) -ne 0 })   # left open for the rest of the day

    Step 'Two apps watching at once'
    $out = & "$to\molecam-probe.exe" pattern 5 share; Write-Host "         $out"; Check 'a second app can join' ($LASTEXITCODE -eq 0); Expect 'pattern' 1

    Step 'Another app already has the real webcam'
    Menu 100; Expect 'card: VIDEO PAUSED' 3; Start-Sleep 1
    $rival = Start-Process "$to\molecam-probe.exe" 'watch', '60', "`"name=$other`"" -PassThru -WindowStyle Hidden -RedirectStandardOutput "$lab\rival.txt"
    Start-Sleep 4; Menu 100; Expect 'pattern' 8
    Check 'both get pictures' (-not $rival.HasExited -and (Get-Content "$lab\rival.txt") -match 'pattern')
    Stop-Process -Id $rival.Id; Start-Sleep 1; Expect 'pattern' 8

    Step 'Blur, black and freeze'
    function Sharp { "$(& "$to\molecam-probe.exe" pattern 3 share)" -match 'delay' }   # the time blocks are too fine to survive a blur
    Check 'sharp to begin with' (Sharp)
    Menu 103; Start-Sleep 1; Check 'blurred' (-not (Sharp))
    Menu 103; Start-Sleep 1; Check 'sharp again' (Sharp)
    Menu 110; Expect 'black' 3                                  # after the zap
    Menu 103; Menu 113; Menu 111; Start-Sleep 1; Check 'stays black whatever else is asked for' ((Seen) -eq 'black'); Menu 103
    Stop-Process -Id $watch.Id; Start-Sleep 2; Start-Watch; Expect 'black' 5
    Check 'nothing shows through on reopening' (-not ((Get-Content "$lab\watch.txt") -match 'pattern|live'))
    Menu 110; Expect 'pattern' 3
    Send 0x312 110 0; Expect 'black' 0.5                        # the shortcut does not wait for the zap
    Menu 116; Start-Sleep 1; Expect 'live' 1; Menu 116; Expect 'black' 2   # the mole, and back to black
    Send 0x312 110 0; Expect 'pattern' 3
    Menu 111; Start-Sleep 1; Check 'freezes' ((Get-Content $log)[-1] -match '  Frozen$'); $a = "$(& "$to\molecam-probe.exe" pattern 3 share)"
    Write-Host "         $a"
    Check 'the frozen picture grows old' ($a -match 'delay (\d+) ms' -and [int]$Matches[1] -gt 800)
    Stop-Process -Id $watch.Id; Start-Sleep 2; Start-Watch; Expect 'black' 5
    Check 'frozen when the call ended: the next one opens in black, with nothing showing through' (-not ((Get-Content "$lab\watch.txt") -match 'pattern|live'))
    Menu 112; Start-Sleep 1; Check 'and comes back' (Sharp)

    Step 'A gesture, seen by the whole app'
    Stop-Process -Id $watch.Id; Start-Sleep 1
    Unplug $other; Set-Fake Shape 3; Plug $other; Start-Sleep 8
    Start-Watch; Expect 'live' 12
    $parties = { @((Get-Content $log) -match 'Confetti, hearts or applause').Count }
    $n = & $parties; Start-Sleep 4; Check 'a thumbs up does nothing until gestures are on' ((& $parties) -eq $n)
    Menu 104; Check 'then it does' (Until 8 { (& $parties) -gt $n })
    Start-Sleep 5; Check 'once, however long it is held' ((& $parties) -eq $n + 1)
    $n = & $parties; Menu 124; Check 'applause from the menu' (Until 5 { (& $parties) -gt $n })
    Menu 118; Check 'the room is learned' (Until 40 { (Get-Content $log) -match 'Room learned' })
    Menu 110; Check 'and stays when the person goes' (Until 5 { (Get-Content $log)[-1] -match 'Vanished, leaving the room$' }); Expect 'live' 1
    Send 0x312 110 0; Expect 'black' 0.5                        # the shortcut means black, from an empty room too
    Send 0x312 110 0; Expect 'live' 3; Menu 119
    Menu 103; Start-Sleep 20
    $id = (App).Id
    $net = @(Get-NetTCPConnection -OwningProcess $id -ErrorAction SilentlyContinue) + @(Get-NetUDPEndpoint -OwningProcess $id -ErrorAction SilentlyContinue)
    Check 'the app has no network connections' ($net.Count -eq 0)
    Stop-Process -Id $watch.Id; Start-Sleep 2; Write-Host "  $((Get-Content $log) -match 'Effects took' | Select-Object -Last 1)"
    Menu 103; Menu 104
    Unplug $other; Set-Fake Shape 0; Plug $other; Start-Sleep 8; Start-Watch; Expect 'pattern' 12

    Step 'Close MoleCam from the menu, mid-call, with its settings open'
    Menu 102; Check 'closes within 5 seconds' (Until 5 { -not (App) }); Check 'and so does the settings window' ((Dialog) -eq 0); Expect 'card: MOLECAM IS NOT RUNNING' 3
    Stop-Process -Id $watch.Id; Start-Sleep 2

    Step 'A webcam that refuses to start, then behaves'
    if ($other -eq 'Test Webcam B') { Plug 'Test Webcam A'; Unplug 'Test Webcam B' }
    Set-Fake Fault 2; Start-App; Start-Watch
    Expect 'card: CAMERA' 8; Set-Fake Fault 0; Expect 'pattern' 8
    Stop-Process -Id $watch.Id

    Step 'Windows restarts its camera service'
    Stop-Service FrameServerMonitor, FrameServer -Force -ErrorAction SilentlyContinue; Start-Sleep 2
    Look 'pattern' 5 | Out-Null

    Step 'Opened and closed 40 times'
    $bad = 0; $t = Get-Date
    1..40 | ForEach-Object { & "$to\molecam-probe.exe" '' 1 | Select-String 'showing' | ForEach-Object { if ("$_" -match 'showing: (nothing|live)') { $bad++ } }; if ($LASTEXITCODE) { $bad++ } }
    Check ("no failures in {0:n0}s" -f ((Get-Date) - $t).TotalSeconds) ($bad -eq 0)
    Look 'pattern' 4 | Out-Null

    Step "Watched for $SoakMinutes minutes, with blur and gestures on"
    Menu 103; Menu 104
    $service = { Get-Process -Id (Get-CimInstance Win32_Service -Filter "Name='FrameServer'").ProcessId }
    $soak = Start-Process "$to\molecam-probe.exe" 'pattern', ($SoakMinutes * 60) -RedirectStandardOutput "$lab\soak.txt" -PassThru -WindowStyle Hidden
    $null = $soak.Handle
    Start-Sleep 30
    $a1 = App; $s1 = & $service; $cpu = $a1.CPU; $scpu = $s1.CPU; $t = Get-Date
    Start-Sleep ($SoakMinutes * 60 - 45)
    $a2 = App; $s2 = & $service; $sec = ((Get-Date) - $t).TotalSeconds
    "  app      {0:n0} -> {1:n0} MB, {2} -> {3} handles, {4:n0}% of one core" -f ($a1.PrivateMemorySize64 / 1MB), ($a2.PrivateMemorySize64 / 1MB), $a1.HandleCount, $a2.HandleCount, (100 * ($a2.CPU - $cpu) / $sec) | Write-Host
    "  service  {0:n0} -> {1:n0} MB, {2} -> {3} handles, {4:n0}% of one core (both cameras)" -f ($s1.PrivateMemorySize64 / 1MB), ($s2.PrivateMemorySize64 / 1MB), $s1.HandleCount, $s2.HandleCount, (100 * ($s2.CPU - $scpu) / $sec) | Write-Host
    $soak.WaitForExit(60000) | Out-Null; Write-Host "  $(Get-Content "$lab\soak.txt")"
    Check 'still live at the end' ($soak.ExitCode -eq 0)
    Check 'no memory growth in the app' (($a2.PrivateMemorySize64 - $a1.PrivateMemorySize64) -lt 20MB)
    Check 'no memory growth in the service' (($s2.PrivateMemorySize64 - $s1.PrivateMemorySize64) -lt 40MB)
    Check 'no handle leak' (($a2.HandleCount - $a1.HandleCount) -lt 50 -and ($s2.HandleCount - $s1.HandleCount) -lt 80)

    Menu 103; Menu 104

    Step 'Who used the network, in all that time'
    $up = @(Get-Connections 'MoleCamUpdate.exe')
    Check "Windows saw the updater look for updates ($($up.Count) entries), so it would have seen the rest" ($up.Count -gt 0)
    foreach ($program in 'MoleCam.exe', 'molecam-probe.exe') { $made = @(Get-Connections $program); Check "$program never tried $made" (-not $made) }

    Step 'Uninstall while it is in use'
    Start-Watch; Expect 'pattern' 8
    Copy-Item $log "$lab\log.txt"
    Menu 101; Start-Sleep 1   # start with Windows, which must go too
    Uninstall-MoleCam
    $left = @(Get-Leftovers); Check "nothing left behind $left" (-not $left)
    & "$Build\molecam-probe.exe" pattern 8 'name=Test Webcam A' | Out-Host; Check 'the real webcam still works' ($LASTEXITCODE -eq 0)
} catch {
    $failed.Add("stopped by an error: $_"); Write-Host $_ $_.ScriptStackTrace
} finally {
    Write-Host "`n=== App log"; if (Test-Path $log) { Get-Content $log | Out-Host } elseif (Test-Path "$lab\log.txt") { Get-Content "$lab\log.txt" | Out-Host }
    Write-Host "`n=== Long call"; Get-Content "$lab\watch.txt" -ErrorAction SilentlyContinue | Out-Host
    $crash = Get-WinEvent -FilterHashtable @{ LogName = 'Application'; ProviderName = 'Application Error'; StartTime = (Get-Date).AddMinutes(-30) } -ErrorAction SilentlyContinue |
        Where-Object Message -Match 'MoleCam|FakeWebcam|FrameServer|molecam-probe'
    Check 'no crashes recorded by Windows' (-not $crash); $crash | ForEach-Object { $_.Message | Out-Host }
}
if ($failed.Count) { Write-Host "`n$($failed.Count) FAILED:"; $failed | ForEach-Object { Write-Host "  $_" }; exit 1 }
Write-Host "`nEverything passed"

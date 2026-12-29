# TEST ONLY, never for main. Installs the signed release as the Microsoft Store would, and looks at it as somebody who is not an administrator.
param([Parameter(Mandatory)][string]$Build)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '../tests/setup.ps1')
Get-Probe $Build
$results = [Collections.Generic.List[string]]::new()
function Note($what, $value) { $line = "| $what | $value |"; $results.Add($line); Write-Host "RESULT $line" }
$to = Join-Path $env:ProgramFiles 'MoleCam'
$switches = '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/RESTARTEXITCODE=3010'
$setup = 'C:\Users\Public\MoleCam-setup.exe'
Invoke-WebRequest https://github.com/molehome/MoleCam/releases/download/v0.8.1/MoleCam-setup.exe -OutFile $setup
if ((Get-FileHash $setup).Hash -ne '806751d86050688acab2283494027eb71cd5080e4ff70378af31963fc88ac116') { throw 'Not the signed release' }
$s = Get-AuthenticodeSignature $setup
Note 'Signature' "$($s.Status), $($s.SignerCertificate.Subject)"

function Install { $p = Start-Process $setup $switches -PassThru; if (-not $p.WaitForExit(300000)) { throw 'Setup hung' }; $p.ExitCode }
function Remove { $p = Start-Process (Get-ItemProperty $entry).UninstallString.Trim('"') '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -Wait -PassThru; $p.ExitCode }

# --- everything that Setup installs must be signed
$code = Install; Note 'Install with the Store switches: exit code' $code
$bad = @(Get-ChildItem $to -Recurse -File -Include *.exe, *.dll | Where-Object { (Get-AuthenticodeSignature -LiteralPath $_.FullName).Status -ne 'Valid' })
Note 'Program files not signed' $(if ($bad) { $bad.Name -join ', ' } else { 'none' })
$e = Get-ItemProperty $entry; Note 'In Installed apps' "$($e.DisplayName) $($e.DisplayVersion), $($e.Publisher)"
Note 'App started by itself after a silent install' ([bool](Get-Process MoleCam -ErrorAction SilentlyContinue))
Note 'Install again over the top: exit code' (Install)

# --- somebody who is not an administrator
$password = [guid]::NewGuid().ToString('n') + 'aA1!'
$secure = ConvertTo-SecureString $password -AsPlainText -Force
New-LocalUser standard -Password $secure -PasswordNeverExpires | Out-Null
Add-LocalGroupMember Users standard -ErrorAction SilentlyContinue
$login = [pscredential]::new("$env:COMPUTERNAME\standard", $secure)
$sid = (Get-LocalUser standard).SID.Value
Copy-Item (Split-Path $probe) C:\Users\Public\probe -Recurse
$out = 'C:\Users\Public\out.txt'
function As($file, [string[]]$with, [switch]$Leave) {
    $p = Start-Process $file $with -Credential $login -WorkingDirectory C:\Users\Public -PassThru -LoadUserProfile -RedirectStandardOutput "$out.$([guid]::NewGuid().ToString('n'))"
    if ($Leave) { return $p }
    if (-not $p.WaitForExit(60000)) { $p.Kill(); return 'hung' }
    $p.ExitCode
}
function AsText([string]$command) {
    $file = "C:\Users\Public\$([guid]::NewGuid().ToString('n')).txt"
    $p = Start-Process cmd.exe '/c', "$command > $file 2>&1" -Credential $login -WorkingDirectory C:\Users\Public -PassThru -LoadUserProfile
    if (-not $p.WaitForExit(60000)) { $p.Kill(); return 'hung' }
    (Get-Content $file -Raw)
}
Write-Host (AsText 'whoami /groups | findstr /i "administrators level"')
$direct = try { "ran, exit code $(As $setup $switches)" } catch { "$($_.Exception.Message)" }
Note 'Standard user runs Setup, no administrator to ask' $direct

$look = 'C:\Users\Public\probe\molecam-probe.exe'
# Settings > Privacy > Camera, for that person: Windows Server starts with it off
foreach ($k in 'webcam', 'webcam\NonPackaged') { [void](As reg.exe 'add', "HKCU\Software\Microsoft\Windows\CurrentVersion\CapabilityAccessManager\ConsentStore\$k", '/v', 'Value', '/d', 'Allow', '/f') }
Restart-Service camsvc -Force; Start-Sleep 2
$home2 = (Get-ItemProperty "HKLM:\Software\Microsoft\Windows NT\CurrentVersion\ProfileList\$sid").ProfileImagePath
Write-Host "Their folder: $home2"
$app = As "$to\MoleCam.exe" '--test-pattern', '--quiet' -Leave
Start-Sleep 8
Note 'Standard user: app stays running' (-not $app.HasExited)
$seen = AsText "$look `"`" 3"; Write-Host $seen
Note 'Standard user: camera in the list' ($seen -match 'Camera: MoleCam')
$pattern = AsText "$look pattern 8"; Write-Host $pattern
Note 'Standard user: live picture' ($pattern -match 'pattern')

# --- removed by an administrator, who is another person to Windows
Note 'Administrator uninstalls: exit code' (Remove)
Start-Sleep 3
Note 'The program is gone' (-not (Test-Path $to))
$hive = "Registry::HKEY_USERS\$sid"
$holder = As cmd.exe '/c', 'ping -n 60 127.0.0.1' -Leave; Start-Sleep 3   # keeps that person's settings loaded
Note 'Left for the standard user: settings' (Test-Path "$hive\Software\MoleCam")
Note 'Left for the standard user: log folder' (Test-Path "$home2\AppData\Local\MoleCam")
$after = AsText "$look `"`" 3"; Write-Host $after
Note 'Left for the standard user: camera in the list' ($after -match 'Camera: MoleCam')
Stop-Process $holder -Force -ErrorAction SilentlyContinue

# --- and does installing it again put things right?
Note 'Install again: exit code' (Install)
$app = As "$to\MoleCam.exe" '--test-pattern', '--quiet' -Leave; Start-Sleep 8
Note 'Standard user: live picture again' ((AsText "$look pattern 8") -match 'pattern')
Note 'Standard user takes the camera away first (--unregister): exit code' (As "$to\MoleCam.exe" '--unregister', '--quiet')
Stop-Process $app -Force -ErrorAction SilentlyContinue
Note 'Then the administrator uninstalls: exit code' (Remove)
Note 'Camera still in the list' ((AsText "$look `"`" 3") -match 'Camera: MoleCam')
'| Check | Result |', '|---|---|' + $results | Out-Null
@('| Check | Result |', '|---|---|') + $results | Add-Content $env:GITHUB_STEP_SUMMARY
exit 0

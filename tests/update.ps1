# Updates an installed MoleCam from a server on this computer: first with forgeries, then for real. For throwaway machines only.
param([Parameter(Mandatory)][string]$Setup, [Parameter(Mandatory)][string]$Newer, [Parameter(Mandatory)][string]$NewerVersion, [Parameter(Mandatory)][string]$Build,
      [string]$Checked)   # a build with the memory checker, to try the updater from instead. See memory.ps1
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'setup.ps1')
Get-Probe $Build
$to = Join-Path $env:ProgramFiles 'MoleCam'; $mine = Join-Path $env:LOCALAPPDATA 'MoleCam\update'
$www = Join-Path $env:TEMP 'molecam-www'; $tag = "$www\v$NewerVersion"; $port = 8765
$failed = [Collections.Generic.List[string]]::new()
function Check($what, [bool]$ok) { Write-Host ("  {0}  {1}" -f ($ok ? 'ok    ' : 'FAILED'), $what); if (-not $ok) { $failed.Add($what) } }
function Until($seconds, [scriptblock]$test) { for ($i = 0; $i -lt $seconds * 2; $i++) { if (& $test) { return $true }; Start-Sleep -Milliseconds 500 }; $false }
# Not -Wait: that waits for MoleCam too, which the updater opens again and leaves open
function Ended($p, $seconds = 300) { $null = $p.Handle; if ($p.WaitForExit($seconds * 1000)) { $p.ExitCode } else { $p.Kill(); "still running after $seconds seconds" } }
function Ask { Ended (Start-Process "$to\MoleCamUpdate.exe" $args -PassThru) }
function Installed { (Get-ItemProperty $entry).DisplayVersion }
function NewKey {
    $how = New-Object Security.Cryptography.CngKeyCreationParameters; $how.ExportPolicy = 'AllowPlaintextExport'
    $k = [Security.Cryptography.CngKey]::Create([Security.Cryptography.CngAlgorithm]::ECDsaP256, [NullString]::Value, $how); if (-not $k.IsEphemeral) { throw "Windows kept the key" }
    $b = $k.Export([Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
    @{ Private = [Convert]::ToBase64String($b); Public = -join ($b[8..71] | ForEach-Object { $_.ToString('x2') }) }
}
function Publish($key, $version = $NewerVersion) {
    $env:UPDATE_KEY = $key.Private
    & (Join-Path $PSScriptRoot '../tools/release/sign.ps1') "$www\MoleCam-setup.exe" $version $key.Public | Out-Null
    $env:UPDATE_KEY = $null
}

$setupPath = (Resolve-Path $Setup).Path
Invoke-Setup $setupPath
$before = Installed; Write-Host "Installed: $before"
Check 'the real updater accepts nothing while there is no key, or no release' ((Ask check) -in 0, 1, 10)
Copy-Item "$($Checked ? $Checked : $Build)\MoleCamUpdateTest.exe" "$to\MoleCamUpdate.exe" -Force
if ($Checked) {
    Copy-Item "$Checked\clang_rt.asan_dynamic-x86_64.dll" $to
    # The checker uses these, and would take MoleCam's. Setup could not replace them while the updater waits for it. Windows has its own on this machine.
    Remove-Item "$to\vcruntime140*.dll", "$to\msvcp140*.dll"
}
Remove-Item $www -Recurse -Force -ErrorAction SilentlyContinue; New-Item $tag -ItemType Directory -Force | Out-Null
$ours = NewKey; $theirs = NewKey
"http://127.0.0.1:$port/ $($ours.Public)" | Set-Content "$to\update-test.txt" -Encoding ascii
$server = Start-Process python '-m', 'http.server', $port, '--bind', '127.0.0.1', '--directory', "`"$www`"" -PassThru -WindowStyle Hidden
try {
    Check 'the server is up' (Until 20 { try { (Invoke-WebRequest "http://127.0.0.1:$port/").StatusCode -eq 200 } catch { $false } })
    Write-Host '--- looking'
    Check 'no release to be found: it says it could not look' ((Ask check) -eq 1)
    Copy-Item $Newer "$www\MoleCam-setup.exe"; Copy-Item $Newer "$tag\MoleCam-setup.exe"
    Publish $ours $before;  Check 'the same version: nothing to do' ((Ask check) -eq 0)
    Publish $ours '0.0.1';  Check 'an older version: nothing to do' ((Ask check) -eq 0)
    Publish $theirs;        Check 'signed with another key: refused' ((Ask check) -eq 2)
    Publish $ours;          Check 'a newer version is found' ((Ask check) -eq 10 -and (Get-ItemProperty 'HKCU:\Software\MoleCam').UpdateFound -eq $NewerVersion)
    $good = [IO.File]::ReadAllBytes("$www\update.txt")
    $changed = [byte[]]$good.Clone(); $changed[$changed.Length - 2] = $changed[$changed.Length - 2] -bxor 1
    [IO.File]::WriteAllBytes("$www\update.txt", $changed); Check 'one letter changed: refused' ((Ask check) -eq 2)
    [IO.File]::WriteAllBytes("$www\update.txt", $good + [byte]10); Check 'one letter added: refused' ((Ask check) -eq 2)
    [IO.File]::WriteAllBytes("$www\update.txt", $good)
    Rename-Item "$www\update.sig" 'hidden'; Check 'no signature: refused' ((Ask check) -eq 1); Rename-Item "$www\hidden" 'update.sig'

    Write-Host '--- installing what should not be'
    $bytes = [IO.File]::ReadAllBytes("$tag\MoleCam-setup.exe"); $bytes[$bytes.Length / 2] = $bytes[$bytes.Length / 2] -bxor 1
    [IO.File]::WriteAllBytes("$tag\MoleCam-setup.exe", $bytes); Check 'a changed setup program: refused' ((Ask install) -eq 2)
    [IO.File]::WriteAllBytes("$tag\MoleCam-setup.exe", $bytes[0..99999]); Check 'half a setup program: refused' ((Ask install) -eq 2)
    Check 'and deleted' (-not (Test-Path $mine))
    # Swapped after it was checked, just before the administrator's part begins
    $evil = Join-Path $env:TEMP 'molecam-evil'; Remove-Item $evil -Recurse -Force -ErrorAction SilentlyContinue; New-Item $evil -ItemType Directory | Out-Null
    Copy-Item "$www\update.txt", "$www\update.sig" $evil; [IO.File]::WriteAllBytes("$evil\MoleCam-setup.exe", $bytes)
    Check 'swapped behind its back: refused' ((Ask apply "`"$evil`"") -eq 2)
    Check 'and no copy is left in Program Files' (-not (Test-Path "$to\update\MoleCam-setup.exe"))
    Copy-Item $Newer "$evil\MoleCam-setup.exe" -Force; Publish $theirs; Copy-Item "$www\update.txt", "$www\update.sig" $evil -Force
    Check 'a genuine setup program with a forged signature: refused' ((Ask apply "`"$evil`"") -eq 2)
    Publish $ours '0.0.1'; Copy-Item "$www\update.txt", "$www\update.sig" $evil -Force
    Check 'going back to an older version: refused' ((Ask apply "`"$evil`"") -eq 2)
    Publish $ours; Copy-Item "$www\update.txt", "$www\update.sig" $evil -Force; Remove-Item "$evil\MoleCam-setup.exe"
    Check 'taken away, as antivirus would: it says so, and does not call it a forgery' ((Ask apply "`"$evil`"") -eq 6)
    Check 'nothing was installed' ((Installed) -eq $before)
    Copy-Item $Newer "$tag\MoleCam-setup.exe" -Force; Publish $ours

    Write-Host '--- during a call'
    New-Item 'HKCU:\Software\MoleCam' -Force -ErrorAction SilentlyContinue | Out-Null
    Set-ItemProperty 'HKCU:\Software\MoleCam' LookForUpdates 0 -Type DWord; Set-ItemProperty 'HKCU:\Software\MoleCam' Blur 0 -Type DWord
    Start-Process "$to\MoleCam.exe" '--test-pattern', '--quiet'; Start-Sleep 5
    $old = (Get-Process MoleCam).Id
    $call = Start-Process $probe 'watch', '600' -PassThru -WindowStyle Hidden; Start-Sleep 5
    Check 'it waits' ((Ask install) -eq 3 -and (Installed) -eq $before -and (Get-Process -Id $old))
    Stop-Process $call; Start-Sleep 6

    Write-Host '--- Setup does not finish'
    $log = Join-Path $env:LOCALAPPDATA 'MoleCam\log.txt'; $ourUpdater = (Get-FileHash "$to\MoleCamUpdate.exe").Hash
    function Opened($before) { Until 60 { $p = Get-Process MoleCam -ErrorAction SilentlyContinue; $p -and $p.Id -ne $before } }
    function Told { @(Select-String -Path $log -Pattern 'did not finish' -ErrorAction SilentlyContinue).Count }
    function Left { (Get-ItemProperty 'HKCU:\Software\MoleCam').UpdateFailed }
    $held = [IO.File]::Open("$to\README.md", 'Open', 'Read', 'Read')   # Setup cannot replace a file that somebody is reading
    try {
        $said = Ask install; Check "a file is in use: it says that it did not finish ($said)" ($said -eq 7)
        Check 'the version is the old one' ((Installed) -eq $before)
        Check 'MoleCam was closed, and is open again' (Opened $old)
        Check 'it knows, and forgets it once said' (Until 20 { (Told) -eq 1 -and -not (Left) })
        Check 'the updater is still there' ((Get-FileHash "$to\MoleCamUpdate.exe").Hash -eq $ourUpdater)
        # Ended from outside, as antivirus would
        $old = (Get-Process MoleCam).Id
        $p = Start-Process "$to\MoleCamUpdate.exe" install -PassThru; $null = $p.Handle
        Check 'Setup has closed MoleCam' (Until 90 { (Get-Process 'MoleCam-setup*' -ErrorAction SilentlyContinue) -and -not (Get-Process -Id $old -ErrorAction SilentlyContinue) })
        $uses = @((Get-Process MoleCamUpdate).Modules.FileName | Where-Object { $_ -like "$to\*" -and $_ -notmatch '\\(MoleCamUpdate|old)\.exe$|clang_rt' } | Sort-Object -Unique)
        Check "while it waits, the updater uses nothing that Setup has to replace $($uses -join ', ')" (-not $uses)
        Get-Process 'MoleCam-setup*' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
        Check 'Setup is ended: the updater notices' ($p.WaitForExit(60000) -and $p.ExitCode -eq 7)
        Check 'MoleCam is open again' (Opened $old)
        Check 'and knows' (Until 20 { (Told) -eq 2 -and -not (Left) })
        # As the updater of 0.8.2 and earlier starts Setup, without waiting
        $old = (Get-Process MoleCam).Id
        New-Item "$to\update" -ItemType Directory -Force | Out-Null; Copy-Item $Newer "$to\update\MoleCam-setup.exe" -Force
        $p = Start-Process "$to\update\MoleCam-setup.exe" '/SILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/RELAUNCH' -PassThru
        $said = Ended $p; Check "started by an older updater, Setup fails ($said)" ($said -is [int] -and $said -ne 0 -and (Installed) -eq $before)
        Check 'and opens MoleCam again' (Opened $old)
    } finally { $held.Close() }
    $old = (Get-Process MoleCam).Id

    Write-Host '--- a real update'
    Check 'it is fetched, checked and installed' ((Ask install) -eq 0)
    Check "version $NewerVersion is installed" (Until 120 { (Installed) -eq $NewerVersion })
    Check 'the old app is closed, and MoleCam starts again by itself' (Until 60 { $p = Get-Process MoleCam -ErrorAction SilentlyContinue; $p -and $p.Id -ne $old })
    Check 'the updater was replaced too' (Until 30 { (Get-FileHash "$to\MoleCamUpdate.exe").Hash -eq (Get-FileHash "$Build\MoleCamUpdate.exe").Hash })
    Check 'the download was deleted' (-not (Test-Path $mine))
    Check 'settings are kept' ((Get-ItemProperty 'HKCU:\Software\MoleCam').LookForUpdates -eq 0)
    Check 'nothing is said to have failed' ((Told) -eq 2 -and -not (Left))
    & $probe '' 3 | Out-Host

    Write-Host '--- from an older updater, with another person''s password'
    New-Item "$to\update" -ItemType Directory -Force | Out-Null; Copy-Item $Newer "$to\update\MoleCam-setup.exe" -Force
    $p = Start-Process "$to\update\MoleCam-setup.exe" '/SILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -PassThru
    Check 'Setup closes MoleCam' (Until 60 { -not (Get-Process MoleCam -ErrorAction SilentlyContinue) })
    Check 'and stays to say that it must be opened again' (-not $p.WaitForExit(90000))
    Get-Process 'MoleCam-setup*' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
} finally {
    Stop-Process $server -Force -ErrorAction SilentlyContinue
    Get-Process molecam-probe, MoleCam -ErrorAction SilentlyContinue | Stop-Process -Force
}
Remove-Item "$to\update-test.txt", "$to\clang_rt.asan_dynamic-x86_64.dll" -ErrorAction SilentlyContinue
Uninstall-MoleCam
$left = @(Get-Leftovers); Check "nothing is left behind $($left -join ', ')" ($left.Count -eq 0)
if ($failed) { throw "$($failed.Count) checks failed: $($failed -join '; ')" }
Write-Host 'Updating: passed'
exit 0

# Installs and removes MoleCam the way a person would, but silently. Used by the other tests.
$entry = 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{7C0E8B52-3B0E-4B0D-9C4B-5E0B7A1D6F24}_is1'

function Invoke-Setup([string]$File) {
    $log = Join-Path $env:TEMP 'molecam-setup.log'
    $p = Start-Process $File '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', "/LOG=`"$log`"" -Wait -PassThru
    if ($p.ExitCode) { Get-Content $log -Tail 40 -ErrorAction SilentlyContinue | Out-Host; throw "$(Split-Path $File -Leaf) returned $($p.ExitCode)" }
    foreach ($name in 'MoleCam.exe', 'MoleCamUpdate.exe', 'MoleCamSource.dll', 'molecam-probe.exe', 'onnxruntime.dll') {
        $path = Join-Path $env:ProgramFiles "MoleCam\$name"
        if ($File -notmatch 'unins' -and -not (Test-Path $path)) { throw "Setup did not install $name" }
    }
    $probe = Join-Path $env:ProgramFiles 'MoleCam\molecam-probe.exe'
    if (Test-Path $probe) { Copy-Item $probe $viewer -Force }
}
$viewer = Join-Path $env:TEMP 'molecam-viewer.exe'   # a copy, to look for the camera with once the program is gone

# From the entry that Settings > Apps shows
function Uninstall-MoleCam { Invoke-Setup (Get-ItemProperty $entry).UninstallString.Trim('"') }

# Everything that installing or using MoleCam puts on a computer, and is still there
function Get-Leftovers {
    $places = @{
        'the program'             = Join-Path $env:ProgramFiles 'MoleCam'
        'the log'                 = Join-Path $env:LOCALAPPDATA 'MoleCam'
        'the settings'            = 'HKCU:\Software\MoleCam'
        'the camera registration' = 'HKLM:\Software\Classes\CLSID\{B6C1F0A7-6B0E-4C53-9C2D-2E5A7F41D3C8}'
        'the entry in Settings'   = $entry
        'the Start menu entry'    = Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'MoleCam.lnk'
    }
    foreach ($p in $places.GetEnumerator()) { if (Test-Path -LiteralPath $p.Value) { $p.Key } }
    if (Get-Process MoleCam -ErrorAction SilentlyContinue) { 'the running app' }
    if ((Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -ErrorAction SilentlyContinue).MoleCam) { 'starting with Windows' }
    if (Get-NetFirewallRule -DisplayName 'MoleCam: no network' -ErrorAction SilentlyContinue) { 'the firewall rule' }
    if ((& $viewer '' 1) -match '^Camera: MoleCam') { 'the camera in Windows'' list' }   # as a call app would find it
}

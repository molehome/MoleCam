# Installs and removes MoleCam the way a person would, but silently. Used by the other tests.
$entry = 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{7C0E8B52-3B0E-4B0D-9C4B-5E0B7A1D6F24}_is1'

function Invoke-Setup([string]$File, [string[]]$Also = @()) {
    $log = Join-Path $env:TEMP 'molecam-setup.log'
    $p = Start-Process $File (@('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', "/LOG=`"$log`"") + $Also) -Wait -PassThru
    if ($p.ExitCode) { Get-Content $log -Tail 40 -ErrorAction SilentlyContinue | Out-Host; throw "$(Split-Path $File -Leaf) returned $($p.ExitCode)" }
    foreach ($name in 'MoleCam.exe', 'MoleCamUpdate.exe', 'MoleCamSource.dll', 'onnxruntime.dll') {
        $path = Join-Path $env:ProgramFiles "MoleCam\$name"
        if (-not (Test-Path $path)) { throw "Setup did not install $name" }
    }
    foreach ($name in 'molecam-probe.exe', 'concrt140.dll') {   # which older versions came with
        if (Test-Path (Join-Path $env:ProgramFiles "MoleCam\$name")) { throw "Setup left $name there" }
    }
}

# What the tests look at the camera with, as a call app would. It is not part of MoleCam, so it comes from the build.
$probe = Join-Path $env:TEMP 'molecam-probe\molecam-probe.exe'
function Get-Probe([string]$Build) {
    New-Item (Split-Path $probe) -ItemType Directory -Force | Out-Null
    Copy-Item (Join-Path $Build 'molecam-probe.exe') $probe -Force
    Copy-Item (Join-Path $PSScriptRoot '../pictures') (Split-Path $probe) -Recurse -Force   # to know the cards by
}

# As Settings > Apps does. The program it starts does not wait for the whole of it.
function Uninstall-MoleCam {
    if ((Get-ItemProperty $entry).QuietUninstallString -notmatch '^"([^"]+)" (.+)$') { throw 'The entry in Settings does not say how to uninstall' }
    $p = Start-Process $Matches[1] $Matches[2] -Wait -PassThru
    if ($p.ExitCode) { throw "Uninstalling returned $($p.ExitCode)" }
    Wait-Uninstalled
}
function Wait-Uninstalled {
    for ($i = 0; $i -lt 240; $i++) {
        if (-not (Test-Path $entry) -and -not (Get-Process | Where-Object Name -Match '^(unins000|_unins|_iu14)')) { Start-Sleep 1; return }
        Start-Sleep -Milliseconds 500
    }
    throw 'Uninstalling did not end'
}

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
    if ((& $probe '' 1) -match '^Camera: MoleCam') { 'the camera in Windows'' list' }   # as a call app would find it
}

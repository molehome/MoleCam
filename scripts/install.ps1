#Requires -RunAsAdministrator
# Installs WinCam Motion for this computer. Run it again to update.
[CmdletBinding()] param([switch]$NoStart)
$ErrorActionPreference = 'Stop'
$from = $PSScriptRoot
$to = Join-Path $env:ProgramFiles 'WinCam Motion'
$new = "$to (new)"
# The build fills this in with the SHA-256 of every file (scripts/seal.cmake). Nothing else is installed.
$listed = @'
@FILES@
'@
$rule = 'WinCam Motion: no network'

if ([Environment]::OSVersion.Version.Build -lt 22000) { throw 'WinCam Motion needs Windows 11.' }
$files = foreach ($line in $listed -split '\r?\n') { if ($line -match '^([0-9a-f]{64})  (.+)$') { [pscustomobject]@{ Hash = $Matches[1]; Name = $Matches[2].Replace('/', '\') } } }
if (-not $files) { throw 'This is the installer from the source code. Use the one in a built package.' }

# Copy first and check afterwards, where only an administrator can still change a file. What is installed now stays until all is well.
if (Test-Path -LiteralPath $new) { Remove-Item -LiteralPath $new -Recurse -Force }
try {
    foreach ($f in $files) {
        $source = Join-Path $from $f.Name; $copy = Join-Path $new $f.Name
        if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "$($f.Name) is missing. Extract the whole zip first." }
        New-Item -ItemType Directory -Force (Split-Path $copy) | Out-Null
        Copy-Item -LiteralPath $source -Destination $copy
        if ((Get-FileHash -LiteralPath $copy -Algorithm SHA256).Hash -ne $f.Hash) { throw "$($f.Name) is not the file that was built. Nothing was installed. Download it again." }
    }

    # The DLL must match the computer, because it runs inside a Windows service.
    $bytes = [IO.File]::ReadAllBytes((Join-Path $new 'WinCamMotionSource.dll'))
    $machine = [BitConverter]::ToUInt16($bytes, [BitConverter]::ToInt32($bytes, 0x3C) + 4)
    $built = @{ 0xAA64 = 'Arm64'; 0x8664 = 'X64' }[[int]$machine]
    $pc = [Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
    if ($built -ne $pc) { throw "This download is for $built and this computer is $pc." }

    Get-Process WinCamMotion -ErrorAction SilentlyContinue | Where-Object Path -EQ (Join-Path $to 'WinCamMotion.exe') | Stop-Process -Force
    # Windows keeps the old DLL open. Its camera services start again by themselves when next needed.
    if (Test-Path $to) { Stop-Service FrameServerMonitor, FrameServer -Force -ErrorAction SilentlyContinue; Start-Sleep 1 }

    if (Test-Path $to) { Remove-Item "$to\*" -Recurse -Force }   # nothing old left over
    New-Item -ItemType Directory -Force $to | Out-Null
    Get-ChildItem -LiteralPath $new | Move-Item -Destination $to
    Get-ChildItem $to -Recurse -File | Unblock-File
} finally {
    if (Test-Path -LiteralPath $new) { Remove-Item -LiteralPath $new -Recurse -Force }
}

$dll = Join-Path $to 'WinCamMotionSource.dll'
$r = Start-Process "$env:SystemRoot\System32\regsvr32.exe" -ArgumentList '/s', "`"$dll`"" -Wait -PassThru
if ($r.ExitCode) { throw "Windows would not register the camera (regsvr32 returned $($r.ExitCode))." }

# The app has no reason to use the network, so do not let it.
try {
    Get-NetFirewallRule -DisplayName $rule -ErrorAction SilentlyContinue | Remove-NetFirewallRule
    New-NetFirewallRule -DisplayName $rule -Direction Outbound -Action Block -Program (Join-Path $to 'WinCamMotion.exe') | Out-Null
} catch { Write-Warning "Could not add the firewall rule that keeps the app off the network: $_" }

$menu = Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'WinCam Motion.lnk'
$link = (New-Object -ComObject WScript.Shell).CreateShortcut($menu)
$link.TargetPath = Join-Path $to 'WinCamMotion.exe'
$link.Save()

# Through Explorer, so that the app runs as you and not as administrator.
if (-not $NoStart) { Start-Process explorer.exe -ArgumentList "`"$menu`"" }
Write-Host "Installed in $to. In your call, choose the camera called WinCam Motion."

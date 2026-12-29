# Builds ssign, the independent tool that signs with a Certum certificate kept in Certum's cloud. Needs Rust. No secrets are here.
# Its code was read at this version. Before changing the version, read what changed: this tool is trusted to sign as molehome.
param([Parameter(Mandatory)][string]$To)
$ErrorActionPreference = 'Stop'
$version = '0.1.13'
$sha256 = '41c84430e5dd3e6ac3328f93026c55ca5a73267fd1e069358abe6cf9714d3e98'

$work = Join-Path ([IO.Path]::GetTempPath()) "ssign-$([guid]::NewGuid().ToString('n'))"
New-Item $work -ItemType Directory -Force | Out-Null
$To = (New-Item $To -ItemType Directory -Force).FullName
$crate = Join-Path $work 'ssign.crate'
Invoke-WebRequest "https://static.crates.io/crates/ssign/ssign-$version.crate" -OutFile $crate
if ((Get-FileHash $crate).Hash -ne $sha256) { throw 'That is not the ssign whose code was read' }
Push-Location $work   # and stay outside its folder, whose own settings for Rust are for a part that we do not use
try {
    tar -xzf ssign.crate
    if ($LASTEXITCODE) { throw 'Could not unpack ssign' }
    # --locked: exactly the libraries listed in its Cargo.lock, each checked against the SHA-256 there
    cargo install --path "ssign-$version" --locked --root out
    if ($LASTEXITCODE) { throw 'Could not build ssign' }
    Copy-Item out/bin/ssign.exe (Join-Path $To 'ssign.exe')
} finally { Pop-Location }

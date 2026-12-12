# Run from an x64 MSVC Developer PowerShell with native Windows Perl.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Archive)
$ErrorActionPreference = 'Stop'
$source = (Resolve-Path -LiteralPath $Archive).Path
if ((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne '809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03') {
    throw 'Unexpected OpenSSL 3.5.10 source digest'
}
foreach ($tool in 'cl.exe','perl.exe','nmake.exe','tar.exe') { Get-Command $tool -ErrorAction Stop | Out-Null }
$root = Join-Path $PSScriptRoot '../out'
$target = Join-Path $root 'openssl-3.5.10'
if (Test-Path -LiteralPath $target) { throw 'Use a clean checkout or preserve the existing build before continuing' }
New-Item -ItemType Directory -Force -Path $root | Out-Null
tar.exe -xf $source -C $root
if ($LASTEXITCODE) { throw 'OpenSSL extraction failed' }
Push-Location $target
try {
    perl.exe Configure VC-WIN64A no-shared no-asm no-tests no-module no-autoload-config
    if ($LASTEXITCODE) { throw 'OpenSSL configuration failed' }
    nmake.exe /nologo build_libs
    if ($LASTEXITCODE) { throw 'OpenSSL compilation failed' }
    Get-FileHash libcrypto.lib,libssl.lib
} finally { Pop-Location }

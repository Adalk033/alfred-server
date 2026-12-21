$ErrorActionPreference='Stop'
$repo=Split-Path -Parent $PSScriptRoot
. (Join-Path $repo 'scripts/installer-common.ps1')
$root=Join-Path $repo ('out/installer-runtime-fixture-'+[guid]::NewGuid().ToString('N'))
$payload=Join-Path $root 'payload'
New-Item -ItemType Directory -Path $payload -Force | Out-Null
function FixtureRuntime([string]$version,[bool]$withOpenMp) {
    $x64=Join-Path $root "VC/Redist/MSVC/$version/x64"
    $crt=Join-Path $x64 'Microsoft.VC145.CRT'
    New-Item -ItemType Directory -Path $crt -Force | Out-Null
    foreach($name in 'msvcp140.dll','vcruntime140.dll','vcruntime140_1.dll') {
        Set-Content -LiteralPath (Join-Path $crt $name) -Value "synthetic $version CRT; never executed"
    }
    if($withOpenMp) {
        $omp=Join-Path $x64 'Microsoft.VC145.OpenMP'
        New-Item -ItemType Directory -Path $omp -Force | Out-Null
        Set-Content -LiteralPath (Join-Path $omp 'vcomp140.dll') -Value "synthetic $version OpenMP; never executed"
    }
}
FixtureRuntime '14.51' $true
FixtureRuntime '14.52' $false
$rejected=$false
try { Add-VcRuntime $root $payload } catch {
    if($_.Exception.Message -notmatch 'OpenMP'){throw}
    $rejected=$true
}
if(-not $rejected){throw 'Packaging accepted missing matching OpenMP, or silently used the older runtime'}
FixtureRuntime '14.52' $true
Add-VcRuntime $root $payload
foreach($name in 'msvcp140.dll','vcruntime140.dll','vcruntime140_1.dll','vcomp140.dll') {
    $content=Get-Content -LiteralPath (Join-Path $payload $name) -Raw
    if($content -notmatch '14.52'){throw "Wrong runtime version packaged for $name"}
}
'PASS: matching CRT/OpenMP bundled; missing OpenMP rejects packaging without global fallback'

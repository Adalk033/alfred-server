#Requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('cuda','cpu')][string]$Backend='cuda',
    [string]$CudaArchitecture='120a',
    [string]$VisualStudioRoot='H:\ProgramData\Microsoft\Microsoft_Visual_Studio\18\Community',
    [string]$InnoCompiler,
    [switch]$OfflineDependencies,
    [string]$BuildDirectory,
    [string]$LlamaSource,
    [switch]$SkipBuild
)
$ErrorActionPreference='Stop'
$repo=Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'installer-common.ps1')
$compiler=Find-InnoCompiler $repo $InnoCompiler
if (-not $SkipBuild) {
    & (Join-Path $PSScriptRoot 'build-server.ps1') -Backend $Backend -BuildDirectory $BuildDirectory -LlamaSource $LlamaSource -CudaArchitecture $CudaArchitecture -VisualStudioRoot $VisualStudioRoot -OfflineDependencies:$OfflineDependencies -Tests
}
$build=if($BuildDirectory){[IO.Path]::GetFullPath($BuildDirectory)}else{Join-Path $repo "cmake-build-server-$Backend"}
$cache=Get-Content -LiteralPath (Join-Path $build 'CMakeCache.txt') -Raw
$version=[regex]::Match($cache,'(?m)^CMAKE_PROJECT_VERSION:STATIC=(\d+\.\d+\.\d+)\r?$').Groups[1].Value
if (-not $version) { throw 'No se pudo leer la versión del build.' }
$actualCuda=$cache -match '(?m)^ALFRED_CUDA:BOOL=ON\r?$'
if ($actualCuda -ne ($Backend -eq 'cuda')) { throw 'El backend de la caché no corresponde al paquete solicitado.' }
$architecture=[regex]::Match($cache,'(?m)^ALFRED_CUDA_ARCH:STRING=(.+)\r?$').Groups[1].Value.Trim()
if ($actualCuda -and $architecture -ne $CudaArchitecture) { throw "Arquitectura real $architecture distinta de $CudaArchitecture" }
$stamp=(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+[guid]::NewGuid().ToString('N').Substring(0,6)
$output=Join-Path $repo "out/installers/$stamp"
$payload=Join-Path $output 'payload'
New-Item -ItemType Directory -Path $payload -Force | Out-Null
# CMake may redirect the Release target outside the build tree.
$stage=Join-Path $output 'stage'
& cmake --install $build --config Release --component Runtime --prefix $stage
if ($LASTEXITCODE -ne 0) { throw 'No se pudo preparar el ejecutable de CMake.' }
$binary=Get-Item -LiteralPath (Join-Path $stage 'bin/alfred-server.exe')
if ($binary.VersionInfo.ProductVersion -ne $version) {
    throw "Versión del ejecutable $($binary.VersionInfo.ProductVersion) distinta de la solicitada $version."
}
Copy-Item -LiteralPath $binary.FullName -Destination $payload
Add-VcRuntime $VisualStudioRoot $payload
$thirdParty=Join-Path $payload 'third-party'
New-Item -ItemType Directory -Path $thirdParty | Out-Null
if ($actualCuda) {
    $cudaRoot=[regex]::Match($cache,'(?m)^CUDAToolkit_ROOT:PATH=(.+)\r?$').Groups[1].Value.Trim()
    if (-not $cudaRoot) { $cudaRoot=Join-Path $env:ProgramFiles 'NVIDIA GPU Computing Toolkit/CUDA/v13.5' }
    foreach ($dll in 'cudart64_13.dll','cublas64_13.dll','cublasLt64_13.dll') {
        Copy-Item -LiteralPath (Join-Path $cudaRoot "bin/x64/$dll") -Destination $payload
    }
    Copy-Item -LiteralPath (Join-Path $cudaRoot 'EULA.txt') -Destination (Join-Path $thirdParty 'NVIDIA-CUDA-EULA.txt')
    Copy-Item -LiteralPath (Join-Path $cudaRoot 'LICENSE') -Destination (Join-Path $thirdParty 'NVIDIA-CUDA-LICENSE.txt')
}
foreach ($dependency in 'llama_cpp','httplib','json','spdlog','sqlitecpp') {
    $source=$null
    $override=[regex]::Match($cache,('(?m)^FETCHCONTENT_SOURCE_DIR_'+$dependency.ToUpper()+':PATH=(.+)\r?$')).Groups[1].Value.Trim()
    $configuredSource=$null
    if ($dependency -eq 'llama_cpp') {
        # The native project records the actual source, including per-pin
        # FetchContent directories when no explicit override was supplied.
        $configuredSource=[regex]::Match($cache,'(?m)^llama\.cpp_SOURCE_DIR:STATIC=(.+)\r?$').Groups[1].Value.Trim()
    }
    foreach ($candidate in @($configuredSource, $override, (Join-Path $repo "out/dependencies/$dependency"), (Join-Path $build "_deps/$dependency-src"))) {
        if ($candidate -and (Test-Path -LiteralPath $candidate)) { $source=(Resolve-Path -LiteralPath $candidate).Path; break }
    }
    if (-not $source) { throw "Faltan las fuentes/licencias del build de $dependency" }
    foreach ($file in Get-ChildItem -LiteralPath $source -Recurse -File | Where-Object { $_.Name -match '^(LICENSE|COPYING|NOTICE)(\.|-|$)' }) {
        $relative=$file.FullName.Substring($source.Length+1)
        $target=Join-Path $thirdParty "$dependency/$relative"
        New-Item -ItemType Directory -Path (Split-Path -Parent $target) -Force | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $target
    }
}
foreach ($name in 'LICENSE.txt','THIRD_PARTY_NOTICES.md') { Copy-Item -LiteralPath (Join-Path $repo $name) -Destination $payload }
$tlsRoot=[regex]::Match($cache,'(?m)^ALFRED_TLS_ROOT:PATH=(.+)\r?$').Groups[1].Value.Trim()
if ($tlsRoot) {
    $tlsNotice=Join-Path $thirdParty 'openssl'
    New-Item -ItemType Directory -Path $tlsNotice -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $tlsRoot 'LICENSE.txt') -Destination $tlsNotice
}
Copy-Item -LiteralPath (Join-Path $repo 'docs/INSTALLATION.md') -Destination (Join-Path $payload 'PRIMEROS-PASOS.txt')
Write-PayloadManifest $repo $payload 'Alfred Server' $version @{ backend=$Backend; cuda_architecture=$architecture; weights_included=$false;
    packager_sha256=(Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash.ToLowerInvariant() }
$previousPath=$env:PATH
try {
    $env:PATH="$payload;$env:SystemRoot/System32;$env:SystemRoot"
    $reported=(& (Join-Path $payload 'alfred-server.exe') version) -join ''
    if ($LASTEXITCODE -ne 0 -or $reported.Trim() -ne $version) {
        throw "El Server empaquetado no confirma la versión $version."
    }
    & (Join-Path $payload 'alfred-server.exe') --help | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'El Server empaquetado no arranca.' }
} finally { $env:PATH=$previousPath }
$suffix=if ($actualCuda) { 'cuda-sm'+$architecture.Replace(';','-') } else { 'cpu' }
Invoke-SetupCompiler $compiler (Join-Path $repo 'installer/alfred-server.iss') $payload $output "Alfred-Server-v$version-win-x64-$suffix-setup" $version

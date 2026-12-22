#Requires -Version 5.1
<# Real compiler configure only. Never changes a normal build cache or runs a model. #>
[CmdletBinding()]
param(
 [ValidateSet('cpu','cuda')][string]$Backend='cuda',
 [Parameter(Mandatory=$true)][string]$BuildDirectory,
 [Parameter(Mandatory=$true)][string]$LlamaSource,
 [Parameter(Mandatory=$true)][string]$ReferenceCache
)
$ErrorActionPreference='Stop'
$repo=Split-Path -Parent $PSScriptRoot
$build=[IO.Path]::GetFullPath($BuildDirectory)
$allowed=[IO.Path]::GetFullPath((Join-Path $repo 'out'))+[IO.Path]::DirectorySeparatorChar
if(-not $build.StartsWith($allowed,[StringComparison]::OrdinalIgnoreCase) -or (Test-Path -LiteralPath $build)) {
 throw 'Use a new directory strictly inside this repository out/'
}
New-Item -ItemType Directory -Path $build | Out-Null
$fixture=@'
GGML_OPENMP:BOOL=OFF
ALFRED_INFERENCE_TRACE:BOOL=ON
ALFRED_BUILD_TESTS:BOOL=OFF
OpenMP_CXX_FLAGS:STRING=-alfred-invalid-cached-openmp
OpenMP_CUDA_FLAGS:STRING=-alfred-invalid-cached-openmp
OpenMP_CXX_LIB_NAMES:STRING=alfred_invalid_cached_library
OpenMP_CUDA_LIB_NAMES:STRING=alfred_invalid_cached_library
OpenMP_COMPILE_RESULT_CXX_openmp:INTERNAL=FALSE
'@
$reference=Get-Content -LiteralPath $ReferenceCache -Raw
foreach($dependency in @('HTTPLIB','JSON','SPDLOG','SQLITECPP')) {
 $name='FETCHCONTENT_SOURCE_DIR_'+$dependency
 $match=[regex]::Match($reference,'(?m)^'+$name+':PATH=(.*)\r?$')
 if(-not $match.Success){throw "Reference cache lacks local $dependency source"}
 $source=$match.Groups[1].Value.Trim()
 if(-not (Test-Path -LiteralPath (Join-Path $source 'CMakeLists.txt'))){throw "Missing local dependency $dependency"}
 $fixture+="`n${name}:PATH=$source"
}
$fixture | Set-Content -LiteralPath (Join-Path $build 'CMakeCache.txt') -Encoding UTF8
$report=[ordered]@{status='RUNNING';scope='Real compiler configuration over a synthetic stale cache; no binary or inference validation';backend=$Backend;fixture=$fixture}
try {
 $arguments=@{Backend=$Backend;BuildDirectory=$build;LlamaSource=$LlamaSource;OfflineDependencies=$true;Tests=$true;ConfigureOnly=$true}
 if($Backend -eq 'cuda'){$arguments.CudaArchitecture='120a'}
 & (Join-Path $repo 'scripts/build-server.ps1') @arguments
 $cache=Get-Content -LiteralPath (Join-Path $build 'CMakeCache.txt') -Raw
 function Read-Cache([string]$name) {
  $match=[regex]::Match($cache,'(?m)^'+[regex]::Escape($name)+':[^=]+=(.*)\r?$')
  if(-not $match.Success){throw "Missing cache field $name"}
  return $match.Groups[1].Value.Trim()
 }
 $report.effective=[ordered]@{openmp=(Read-Cache 'GGML_OPENMP');trace=(Read-Cache 'ALFRED_INFERENCE_TRACE');tests=(Read-Cache 'ALFRED_BUILD_TESTS');cxx_flags=(Read-Cache 'OpenMP_CXX_FLAGS')}
 if($report.effective.openmp -ne 'ON' -or $report.effective.trace -ne 'OFF' -or $report.effective.tests -ne 'ON'){throw 'Production build policy inherited diagnostic state'}
 if(-not $report.effective.cxx_flags -or $cache.Contains('alfred-invalid-cached-openmp') -or $cache.Contains('alfred_invalid_cached_library')){throw 'Stale OpenMP detection survived'}
 if($Backend -eq 'cuda') {
  $report.effective.cuda_flags=Read-Cache 'OpenMP_CUDA_FLAGS'
  if($report.effective.cuda_flags -ne '-Xcompiler=-openmp'){throw 'CUDA did not detect the effective host OpenMP flag'}
 }
 # A second installer invocation from the same PowerShell process must remain
 # valid after the first initialized VS; do not test only fresh environments.
 & (Join-Path $repo 'scripts/build-server.ps1') @arguments
 $repeated=Get-Content -LiteralPath (Join-Path $build 'CMakeCache.txt') -Raw
 if($repeated -notmatch '(?m)^GGML_OPENMP:BOOL=ON\r?$' -or
    ($Backend -eq 'cuda' -and $repeated -notmatch '(?m)^OpenMP_CUDA_FLAGS:STRING=-Xcompiler=-openmp\r?$')){throw 'Repeated configure lost OpenMP'}
 $report.repeated_same_process_configure='PASS'
 $report.status='PASS'
} catch {$report.status='FAIL';$report.error_type=$_.Exception.GetType().Name;throw}
finally {$report | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath (Join-Path $build 'build-cache-contract.json') -Encoding UTF8}

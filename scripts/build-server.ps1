#Requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('cuda','cpu')][string]$Backend='cuda',
    [string]$BuildDirectory,
    [string]$CudaArchitecture,
    [string]$VisualStudioRoot='H:\ProgramData\Microsoft\Microsoft_Visual_Studio\18\Community',
    [switch]$OfflineDependencies,
    [switch]$Tests,
    [switch]$ConfigureOnly,
    [string]$LlamaSource
)
$ErrorActionPreference='Stop'
$repo=Split-Path -Parent $PSScriptRoot
if(-not $BuildDirectory){$BuildDirectory=Join-Path $repo "cmake-build-server-$Backend"}
$BuildDirectory=[IO.Path]::GetFullPath($BuildDirectory)
# A previous build can retain both a source override and disconnected=ON.
# Resolve the pin before entering VS/CMake, without checking out over old sources.
$cmakeSource=Get-Content -LiteralPath (Join-Path $repo 'CMakeLists.txt') -Raw
$pin=[regex]::Match($cmakeSource,'set\(ALFRED_LLAMA_REVISION\s+([0-9a-f]{40})\)').Groups[1].Value
if(-not $pin){throw 'Cannot read the pinned llama.cpp revision.'}
$cachePath=Join-Path $BuildDirectory 'CMakeCache.txt'
$cachedSource=$null
if(Test-Path -LiteralPath $cachePath){
    $cachedSource=[regex]::Match((Get-Content -LiteralPath $cachePath -Raw),'(?m)^FETCHCONTENT_SOURCE_DIR_LLAMA_CPP:PATH=(.+)\r?$').Groups[1].Value.Trim()
}
$selectedSource=$null
if($LlamaSource){
    $selectedSource=(Resolve-Path -LiteralPath $LlamaSource -ErrorAction Stop).ProviderPath
    $actual=(& git -C $selectedSource rev-parse HEAD 2>$null) -join ''
    if($LASTEXITCODE -ne 0 -or $actual.Trim() -ne $pin){throw "LlamaSource must match pinned $pin; got '$actual'."}
}else{
    $dependencyRoot=Join-Path $repo 'out/dependencies'
    $candidates=@($cachedSource)
    if(Test-Path -LiteralPath $dependencyRoot){
        $candidates+=@(Get-ChildItem -LiteralPath $dependencyRoot -Directory -Filter 'llama_cpp*' | Select-Object -ExpandProperty FullName)
    }
    $candidates+=Join-Path $BuildDirectory "_deps/llama_cpp-$pin-src"
    $candidates+=Join-Path $BuildDirectory '_deps/llama_cpp-src'
    foreach($candidate in $candidates){
        if(-not $candidate -or -not (Test-Path -LiteralPath (Join-Path $candidate '.git'))){continue}
        $actual=(& git -C $candidate rev-parse HEAD 2>$null) -join ''
        if($LASTEXITCODE -eq 0 -and $actual.Trim() -eq $pin){$selectedSource=(Resolve-Path -LiteralPath $candidate).ProviderPath;break}
    }
}
if($OfflineDependencies -and -not $selectedSource){throw "Offline build needs llama.cpp $pin. Supply -LlamaSource with a matching isolated checkout."}
if($selectedSource){Write-Host "llama.cpp source: $selectedSource ($pin)"}
$devShell=Join-Path $VisualStudioRoot 'Common7\Tools\Launch-VsDevShell.ps1'
if(-not (Test-Path -LiteralPath $devShell)){throw 'Configure VisualStudioRoot for the installed VS toolchain.'}
$requestedVs=[IO.Path]::GetFullPath($VisualStudioRoot).TrimEnd('\','/')
$activeVs=if($env:VSINSTALLDIR){[IO.Path]::GetFullPath($env:VSINSTALLDIR).TrimEnd('\','/')}else{''}
$matchingShell=$env:VSCMD_VER -and $requestedVs.Equals($activeVs,[StringComparison]::OrdinalIgnoreCase) -and
    $env:VSCMD_ARG_TGT_ARCH -in @('x64','amd64') -and $env:VSCMD_ARG_HOST_ARCH -in @('x64','amd64')
if(-not $matchingShell){& $devShell -Arch amd64 -HostArch amd64 -SkipAutomaticLocation}
else{Write-Host 'Reusing the matching x64 Visual Studio environment.'}
$arguments=@('-S',$repo,'-B',$BuildDirectory,'-G','Visual Studio 18 2026','-A','x64',"-DCMAKE_GENERATOR_INSTANCE=$VisualStudioRoot")
# Installer builds must not inherit an OpenMP-off experiment, a stale compiler
# probe, or diagnostic tracing from an existing CMake cache. Diagnostic A/B and
# NVTX builds use isolated direct CMake configurations instead.
$arguments+=@('-UOpenMP_*','-DGGML_OPENMP:BOOL=ON','-DALFRED_INFERENCE_TRACE:BOOL=OFF')
if($Tests){$arguments+='-DALFRED_BUILD_TESTS:BOOL=ON'}
# Do not reuse an old benchmark/baseline executable output redirect.
$arguments+="-DCMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE:PATH=$(Join-Path $BuildDirectory 'Release')"
if($Backend -eq 'cuda'){
    $arguments+=@('-T','v145,cuda=13.5','-DALFRED_CUDA=ON')
    if(-not $CudaArchitecture){
        $cache=Join-Path $BuildDirectory 'CMakeCache.txt'
        if(Test-Path -LiteralPath $cache){$match=[regex]::Match((Get-Content -LiteralPath $cache -Raw),'(?m)^ALFRED_CUDA_ARCH:STRING=(.+)\r?$');if($match.Success){$CudaArchitecture=$match.Groups[1].Value.Trim()}}
    }
    if(-not $CudaArchitecture){throw 'Specify CudaArchitecture for a fresh CUDA build. The reference RTX 5070 build was validated with 120a.'}
    $arguments+="-DALFRED_CUDA_ARCH=$CudaArchitecture"
    $cudaRoot=Join-Path $env:ProgramFiles 'NVIDIA GPU Computing Toolkit\CUDA\v13.5'
    $nvcc=Join-Path $cudaRoot 'bin\nvcc.exe'
    if(-not (Test-Path -LiteralPath $nvcc -PathType Leaf)){throw "CUDA 13.5 compiler not found at $nvcc"}
    # Replace a cached NOTFOUND and use the same toolkit as the VS toolset.
    $arguments+="-DCMAKE_CUDA_COMPILER:FILEPATH=$nvcc"
    $env:PATH="$(Join-Path $cudaRoot 'bin\x64');$(Join-Path $cudaRoot 'bin');$env:PATH"
}else{$arguments+='-DALFRED_CUDA=OFF'}
if($OfflineDependencies){
    $arguments+='-DFETCHCONTENT_FULLY_DISCONNECTED=ON'
    foreach($dependency in @('httplib','json','spdlog','sqlitecpp')){
        $local=Join-Path $repo "out/dependencies/$dependency"
        if(Test-Path -LiteralPath $local){$arguments+="-DFETCHCONTENT_SOURCE_DIR_$($dependency.ToUpper())=$local"}
    }
}else{
    # A cached offline switch must not silently disable dependency updates.
    $arguments+=@('-DFETCHCONTENT_FULLY_DISCONNECTED=OFF','-DFETCHCONTENT_UPDATES_DISCONNECTED=OFF','-DFETCHCONTENT_UPDATES_DISCONNECTED_LLAMA_CPP=OFF')
}
if($selectedSource){
    $arguments+="-DFETCHCONTENT_SOURCE_DIR_LLAMA_CPP:PATH=$selectedSource"
}else{
    # Clear an obsolete override; FetchContent uses a source directory per pin.
    $arguments+='-DFETCHCONTENT_SOURCE_DIR_LLAMA_CPP:PATH='
}
& cmake.exe @arguments
if($LASTEXITCODE -ne 0){throw "CMake configure failed: $LASTEXITCODE"}
if($ConfigureOnly){return}
$buildLog=Join-Path $BuildDirectory 'server-build.log'
& cmake.exe --build $BuildDirectory --config Release --parallel 2 -- /nodeReuse:false /fl "/flp:LogFile=$buildLog;Verbosity=normal;Encoding=UTF-8"
$buildExit=$LASTEXITCODE
if($buildExit -ne 0){
    $message="Server build failed: $buildExit"
    if(Test-Path -LiteralPath $buildLog){
        # MSB3721 repeats the entire nvcc command, obscuring earlier diagnostics.
        $diagnostic=Select-String -LiteralPath $buildLog -Pattern 'nvcc\s+(fatal|error)|ptxas\s+(fatal|error)|fatal error|error\s+(C|LNK|D)\d+|:\s*error\s*[:#]|access is denied|acceso denegado' |
            Where-Object { $_.Line -notmatch 'MSB3721' } | Select-Object -First 1
        if($diagnostic){$message+="`n$($diagnostic.Line.Trim())"}
        $message+="`nMSBuild log: $buildLog"
    }
    throw $message
}
if($Tests){& ctest.exe --test-dir $BuildDirectory -C Release --output-on-failure;if($LASTEXITCODE -ne 0){throw "Server tests failed: $LASTEXITCODE"}}
Write-Output (Join-Path $BuildDirectory 'Release\alfred-server.exe')

#Requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('cuda','cpu')][string]$Backend='cuda',
    [string]$BuildDirectory,
    [string]$CudaArchitecture,
    [string]$VisualStudioRoot='H:\ProgramData\Microsoft\Microsoft_Visual_Studio\18\Community',
    [switch]$OfflineDependencies,
    [switch]$Tests,
    [string]$LlamaSource
)
$ErrorActionPreference='Stop'
$repo=Split-Path -Parent $PSScriptRoot
if(-not $BuildDirectory){$BuildDirectory=Join-Path $repo "cmake-build-server-$Backend"}
$BuildDirectory=[IO.Path]::GetFullPath($BuildDirectory)
$devShell=Join-Path $VisualStudioRoot 'Common7\Tools\Launch-VsDevShell.ps1'
if(-not (Test-Path -LiteralPath $devShell)){throw 'Configure VisualStudioRoot for the installed VS toolchain.'}
& $devShell -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
$arguments=@('-S',$repo,'-B',$BuildDirectory,'-G','Visual Studio 18 2026','-A','x64',"-DCMAKE_GENERATOR_INSTANCE=$VisualStudioRoot")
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
    foreach($dependency in @('llama_cpp','httplib','json','spdlog','sqlitecpp')){
        $local=Join-Path $repo "out/dependencies/$dependency"
        if(Test-Path -LiteralPath $local){$arguments+="-DFETCHCONTENT_SOURCE_DIR_$($dependency.ToUpper())=$local"}
    }
}
if($LlamaSource){
    $source=(Resolve-Path -LiteralPath $LlamaSource -ErrorAction Stop).ProviderPath
    $arguments+="-DFETCHCONTENT_SOURCE_DIR_LLAMA_CPP:PATH=$source"
}
& cmake.exe @arguments
if($LASTEXITCODE -ne 0){throw "CMake configure failed: $LASTEXITCODE"}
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

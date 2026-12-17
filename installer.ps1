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
& (Join-Path $PSScriptRoot 'scripts/build-installer.ps1') @PSBoundParameters

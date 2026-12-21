# Shared packaging helpers, kept locally so this repository builds independently.
Set-StrictMode -Version Latest

function Find-InnoCompiler([string]$Repo, [string]$ExplicitPath) {
    if ($ExplicitPath) {
        if (-not (Test-Path -LiteralPath $ExplicitPath -PathType Leaf)) { throw "No existe ISCC: $ExplicitPath" }
        return (Resolve-Path -LiteralPath $ExplicitPath).Path
    }
    $command = Get-Command ISCC.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    $candidates = @((Join-Path $Repo 'out/setup-tools/InnoSetup6/ISCC.exe'))
    if ($command) { $candidates += $command.Source }
    foreach ($base in @(${env:ProgramFiles(x86)}, $env:ProgramFiles, (Join-Path $env:LOCALAPPDATA 'Programs'))) {
        if ($base) { foreach ($version in '7','6') { $candidates += Join-Path $base "Inno Setup $version/ISCC.exe" } }
    }
    foreach ($candidate in $candidates) { if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate } }
    throw 'Instala Inno Setup 6/7 o indica -InnoCompiler C:/ruta/ISCC.exe. No se descarga ni instala automáticamente.'
}

function Add-VcRuntime([string]$VisualStudioRoot, [string]$Payload) {
    $candidates = @(Get-ChildItem -Path (Join-Path $VisualStudioRoot 'VC/Redist/MSVC/*/x64/Microsoft.VC*.CRT') -Directory |
        Sort-Object FullName -Descending)
    if ($candidates.Count -eq 0) { throw 'No se encontró el redistribuible Visual C++ x64 de Visual Studio.' }
    foreach ($file in Get-ChildItem -LiteralPath $candidates[0].FullName -File -Filter '*.dll') {
        Copy-Item -LiteralPath $file.FullName -Destination $Payload -Force
    }
    foreach ($name in 'msvcp140.dll','vcruntime140.dll','vcruntime140_1.dll') {
        if (-not (Test-Path -LiteralPath (Join-Path $Payload $name))) { throw "Falta runtime $name" }
    }
    # /openmp imports VCOMP140.DLL. It is a separate redistributable from CRT;
    # finding it in System32 on the build machine does not make a portable package.
    # Use only the same x64/version directory selected for CRT, never onecore/x86
    # or an unrelated globally installed copy.
    $openmp = @(Get-ChildItem -LiteralPath $candidates[0].Parent.FullName -Directory -Filter 'Microsoft.VC*.OpenMP' |
        Sort-Object FullName -Descending)
    if ($openmp.Count -eq 0) { throw 'No se encontró el redistribuible OpenMP x64 junto al CRT seleccionado.' }
    $openmpDll = Join-Path $openmp[0].FullName 'vcomp140.dll'
    if (-not (Test-Path -LiteralPath $openmpDll -PathType Leaf)) { throw 'Falta runtime OpenMP vcomp140.dll.' }
    Copy-Item -LiteralPath $openmpDll -Destination $Payload -Force
}

function Write-PayloadManifest([string]$Repo, [string]$Payload, [string]$Product, [string]$Version, [hashtable]$Metadata) {
    $files = @(Get-ChildItem -LiteralPath $Payload -Recurse -File)
    foreach ($file in $files) {
        if ($file.Extension -in '.gguf','.db','.sqlite','.sqlite3','.key','.dpapi','.snapshot','.pdb','.lib' -or
            $file.Name -match '^\.env($|\.)|^(server\.json|api-connection\.json|server\.lock)$|\.(db-wal|db-shm)$') {
            throw "Archivo de datos o desarrollo prohibido en paquete: $($file.FullName)"
        }
    }
    $manifest = [ordered]@{ schema_version=1; product=$Product; version=$Version;
        source_commit=((& git -C $Repo rev-parse HEAD) -join '').Trim(); metadata=$Metadata;
        files=@($files | Sort-Object FullName | ForEach-Object {
            [ordered]@{ path=$_.FullName.Substring($Payload.Length + 1).Replace('\','/');
                bytes=$_.Length; sha256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant() }
        }) }
    $manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $Payload 'package-manifest.json') -Encoding UTF8
}

function Invoke-SetupCompiler([string]$Compiler, [string]$Script, [string]$Payload, [string]$Output, [string]$Name, [string]$Version) {
    & $Compiler "/DMyAppVersion=$Version" "/DSourceDir=$Payload" "/O$Output" "/F$Name" $Script
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup falló: $LASTEXITCODE" }
    $setup = Join-Path $Output "$Name.exe"
    if (-not (Test-Path -LiteralPath $setup -PathType Leaf)) { throw 'No se generó setup.exe.' }
    (Get-FileHash -LiteralPath $setup -Algorithm SHA256).Hash.ToLowerInvariant() + "  $Name.exe" |
        Set-Content -LiteralPath "$setup.sha256" -Encoding ASCII
    Write-Output $setup
}

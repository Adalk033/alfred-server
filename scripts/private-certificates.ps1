#Requires -Version 7.4
using namespace System.Security.Cryptography
using namespace System.Security.Cryptography.X509Certificates
using namespace System.Security.AccessControl
using namespace System.Security.Principal
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('NewCA','Issue','Inspect')][string]$Action,
    [Parameter(Mandatory)][string]$Authority,
    [string]$OutputDirectory,
    [string]$Address,
    [securestring]$Password
)
$ErrorActionPreference = 'Stop'
if (!$IsWindows) { throw 'Windows private directory permissions required' }

function New-PrivateCertificateFolder([string]$Path) {
    if (!$Path -or (Test-Path -LiteralPath $Path)) { throw 'Provide a new, empty destination name' }
    $dest = [IO.DirectoryInfo]::new([IO.Path]::GetFullPath($Path))
    if (!$dest.Parent.Exists) { throw 'Parent directory must exist' }
    for ($node = $dest.Parent; $node; $node = $node.Parent) {
        if ($node.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Linked path denied' }
    }
    $acl = [DirectorySecurity]::new()
    $acl.SetAccessRuleProtection($true,$false)
    foreach ($sid in [WindowsIdentity]::GetCurrent().User, [SecurityIdentifier]::new('S-1-5-18')) {
        $acl.AddAccessRule([FileSystemAccessRule]::new($sid,'FullControl','ContainerInherit,ObjectInherit','None','Allow'))
    }
    [IO.FileSystemAclExtensions]::Create($dest,$acl)
    return $dest.FullName
}

function Write-NewPem([string]$Path,[string]$Value) {
    $file = [IO.File]::Open($Path,'CreateNew','Write','None')
    try { $file.Write([Text.Encoding]::ASCII.GetBytes($Value)) } finally { $file.Dispose() }
}

$now = [DateTimeOffset]::UtcNow
$sha = [HashAlgorithmName]::SHA256
$caFile = Join-Path $Authority 'ca.crt'
$privateFile = Join-Path $Authority 'authority.encrypted.pem'
if ($Action -eq 'Inspect') {
    $public = [X509Certificate2]::CreateFromPem([IO.File]::ReadAllText($caFile))
    try {
        [pscustomobject]@{Subject=$public.Subject; SHA256=$public.GetCertHashString($sha); Expires=$public.NotAfter}
    } finally { $public.Dispose() }
    return
}
if (!$Password) { $Password = Read-Host 'Offline CA passphrase' -AsSecureString }
if ($Password.Length -lt 16) { throw 'Use a CA passphrase of at least 16 characters' }
$key = [ECDsa]::Create([System.Security.Cryptography.ECCurve+NamedCurves]::nistP256)
$pass = [Net.NetworkCredential]::new('', $Password).Password
$issuer = $null
$certificate = $null
try {
    if ($Action -eq 'NewCA') {
        $request = [CertificateRequest]::new('CN=Alfred Private Root', $key, $sha)
        $request.CertificateExtensions.Add([X509BasicConstraintsExtension]::new($true,$true,0,$true))
        $request.CertificateExtensions.Add([X509KeyUsageExtension]::new([X509KeyUsageFlags]::KeyCertSign -bor [X509KeyUsageFlags]::CrlSign,$true))
        $request.CertificateExtensions.Add([X509SubjectKeyIdentifierExtension]::new($request.PublicKey,$false))
        $certificate = $request.CreateSelfSigned($now.AddMinutes(-5),$now.AddYears(5))
        $pbe = [PbeParameters]::new([PbeEncryptionAlgorithm]::Aes256Cbc,$sha,600000)
        $encrypted = $key.ExportEncryptedPkcs8PrivateKeyPem($pass,$pbe)
        $null = New-PrivateCertificateFolder $Authority
        Write-NewPem $privateFile $encrypted
        Write-NewPem $caFile $certificate.ExportCertificatePem()
    } else {
        if ($Address -notmatch '^(10\.|192\.168\.|172\.(1[6-9]|2[0-9]|3[01])\.|127\.0\.0\.1$)' -or
            ([Net.IPAddress]::Parse($Address)).ToString() -cne $Address) { throw 'Expected private IPv4' }
        $issuer = [X509Certificate2]::CreateFromEncryptedPemFile($caFile,$pass,$privateFile)
        if ($issuer.NotAfter.ToUniversalTime() -le $now.AddDays(90).UtcDateTime) { throw 'Renew CA first' }
        $request = [CertificateRequest]::new('CN=Alfred Server',$key,$sha)
        $request.CertificateExtensions.Add([X509BasicConstraintsExtension]::new($false,$false,0,$true))
        $request.CertificateExtensions.Add([X509KeyUsageExtension]::new([X509KeyUsageFlags]::DigitalSignature,$true))
        $usage = [OidCollection]::new()
        $null = $usage.Add([Oid]::new('1.3.6.1.5.5.7.3.1'))
        $request.CertificateExtensions.Add([X509EnhancedKeyUsageExtension]::new($usage,$false))
        $san = [SubjectAlternativeNameBuilder]::new()
        $san.AddIpAddress([Net.IPAddress]::Parse($Address))
        $request.CertificateExtensions.Add($san.Build())
        $serial = [RandomNumberGenerator]::GetBytes(16)
        $certificate = $request.Create($issuer,$now.AddMinutes(-1),$now.AddDays(90),$serial)
        $folder = New-PrivateCertificateFolder $OutputDirectory
        Write-NewPem (Join-Path $folder 'server.key') $key.ExportPkcs8PrivateKeyPem()
        Write-NewPem (Join-Path $folder 'server.crt') $certificate.ExportCertificatePem()
        Write-NewPem (Join-Path $folder 'ca.crt') $issuer.ExportCertificatePem()
    }
    [pscustomobject]@{Subject=$certificate.Subject; SHA256=$certificate.GetCertHashString($sha); Expires=$certificate.NotAfter}
} finally {
    $pass = $null
    if ($issuer) { $issuer.Dispose() }
    if ($certificate) { $certificate.Dispose() }
    if ($key) { $key.Dispose() }
}

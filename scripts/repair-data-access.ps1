#Requires -Version 5.1
[CmdletBinding(SupportsShouldProcess=$true, ConfirmImpact='High')]
param(
    [Parameter(Mandatory=$true)][string]$DataDirectory,
    [Parameter(Mandatory=$true)][string]$UserSid,
    [Parameter(Mandatory=$true)][string]$BackupPath,
    [switch]$Apply
)
$ErrorActionPreference='Stop'
# Explicit offline recovery only. Never called by startup or the installer.
$root=[IO.Path]::GetFullPath($DataDirectory).TrimEnd('\','/')
if ((Split-Path -Leaf $root) -ne 'AlfredServer') { throw 'Select the AlfredServer data directory, not its parent or installation directory.' }
$sid=New-Object System.Security.Principal.SecurityIdentifier($UserSid)
if ($sid.Value -notmatch '^S-1-5-21-\d+-\d+-\d+-\d+$') { throw 'Use the intended Windows account SID, not a group or well-known SID.' }
if (Test-Path -LiteralPath $BackupPath) { throw 'Choose a new ACL backup path.' }
$backupFull=[IO.Path]::GetFullPath($BackupPath)
if ($backupFull.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase)) { throw 'Store the ACL backup outside the data directory.' }
$items=New-Object 'System.Collections.Generic.List[object]'
$pending=New-Object 'System.Collections.Generic.Stack[string]'
$pending.Push($root)
while ($pending.Count) {
    $item=Get-Item -LiteralPath $pending.Pop() -Force
    if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Refusing link/reparse point: $($item.FullName)" }
    $acl=Get-Acl -LiteralPath $item.FullName
    $items.Add([pscustomobject]@{Path=$item.FullName;Directory=$item.PSIsContainer;Acl=$acl})
    if ($item.PSIsContainer) {
        foreach ($child in Get-ChildItem -LiteralPath $item.FullName -Force) { $pending.Push($child.FullName) }
    }
}
if (-not $Apply) {
    [pscustomobject]@{Mode='PLAN_ONLY';DataDirectory=$root;UserSid=$sid.Value;Objects=$items.Count;BackupPath=$backupFull}
    return
}
if (-not $PSCmdlet.ShouldProcess($root,"Back up ACLs and grant only account $($sid.Value) access to $($items.Count) existing objects; stop Server first")) { return }
$backup=@($items | ForEach-Object { [pscustomobject]@{Path=$_.Path;Sddl=$_.Acl.Sddl} })
# Refuse to mutate anything unless the complete metadata backup was written.
$backup | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $backupFull -Encoding UTF8
foreach ($entry in $items) {
    $inheritance=[System.Security.AccessControl.InheritanceFlags]::None
    if ($entry.Directory) { $inheritance=[System.Security.AccessControl.InheritanceFlags]'ContainerInherit,ObjectInherit' }
    $rule=New-Object System.Security.AccessControl.FileSystemAccessRule($sid,
        [System.Security.AccessControl.FileSystemRights]::FullControl,$inheritance,
        [System.Security.AccessControl.PropagationFlags]::None,
        [System.Security.AccessControl.AccessControlType]::Allow)
    $entry.Acl.SetAccessRule($rule)
    Set-Acl -LiteralPath $entry.Path -AclObject $entry.Acl
}
[pscustomobject]@{Mode='APPLIED';Objects=$items.Count;BackupPath=$backupFull;UserSid=$sid.Value}

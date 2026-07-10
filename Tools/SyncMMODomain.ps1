[CmdletBinding()]
param(
    [string]$ServerRepository,
    [switch]$Check
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$ClientRepository = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if ([string]::IsNullOrWhiteSpace($ServerRepository)) {
    $ServerRepository = Join-Path $ClientRepository '..\server_mmorpg'
}

$ServerRepository = [System.IO.Path]::GetFullPath($ServerRepository)
$SourceDirectory = Join-Path $ServerRepository 'share\mmo'
$TargetDirectory = Join-Path $ClientRepository 'Source\GameProtocol\Public\MMO\Domain'

if (-not (Test-Path -LiteralPath $SourceDirectory -PathType Container)) {
    throw "Canonical MMO domain directory was not found: $SourceDirectory"
}

$SourceHeaders = @(Get-ChildItem -LiteralPath $SourceDirectory -File -Filter '*.h' | Sort-Object Name)
if ($SourceHeaders.Count -eq 0) {
    throw "Canonical MMO domain directory contains no headers: $SourceDirectory"
}

$ExpectedNames = @($SourceHeaders.Name)
$Differences = [System.Collections.Generic.List[string]]::new()

foreach ($SourceHeader in $SourceHeaders) {
    $TargetHeader = Join-Path $TargetDirectory $SourceHeader.Name
    if (-not (Test-Path -LiteralPath $TargetHeader -PathType Leaf)) {
        $Differences.Add("missing client mirror: $($SourceHeader.Name)")
        continue
    }

    $SourceHash = (Get-FileHash -LiteralPath $SourceHeader.FullName -Algorithm SHA256).Hash
    $TargetHash = (Get-FileHash -LiteralPath $TargetHeader -Algorithm SHA256).Hash
    if ($SourceHash -ne $TargetHash) {
        $Differences.Add("content differs: $($SourceHeader.Name)")
    }
}

if (Test-Path -LiteralPath $TargetDirectory -PathType Container) {
    $UnexpectedHeaders = @(
        Get-ChildItem -LiteralPath $TargetDirectory -File -Filter '*.h' |
            Where-Object { $_.Name -notin $ExpectedNames } |
            Sort-Object Name
    )
    foreach ($UnexpectedHeader in $UnexpectedHeaders) {
        $Differences.Add("unexpected client mirror: $($UnexpectedHeader.Name)")
    }
}

if ($Check) {
    if ($Differences.Count -gt 0) {
        $Differences | ForEach-Object { Write-Error $_ -ErrorAction Continue }
        throw 'The UE MMO domain mirror is out of sync with server_mmorpg.'
    }

    Write-Output "MMO domain mirror is synchronized ($($SourceHeaders.Count) headers)."
    return
}

if ($Differences | Where-Object { $_ -like 'unexpected client mirror:*' }) {
    $Differences | Where-Object { $_ -like 'unexpected client mirror:*' } | ForEach-Object { Write-Error $_ -ErrorAction Continue }
    throw 'Refusing to delete unexpected client headers. Remove or reconcile them explicitly.'
}

New-Item -ItemType Directory -Path $TargetDirectory -Force | Out-Null
foreach ($SourceHeader in $SourceHeaders) {
    Copy-Item -LiteralPath $SourceHeader.FullName -Destination (Join-Path $TargetDirectory $SourceHeader.Name) -Force
}

Write-Output "Synchronized $($SourceHeaders.Count) MMO domain headers from $SourceDirectory."

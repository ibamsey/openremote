param(
    [string]$HostName = "openplotter.local",
    [string]$User = "pi",
    [switch]$FailOnMissingFiles
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
$targetRoot = Join-Path $repoRoot "openplotter\live-config"
$currentRoot = Join-Path $targetRoot "current"
$snapshotRoot = Join-Path $targetRoot "snapshots"
$timestamp = Get-Date -Format "yyyyMMdd-HHmmss"
$thisSnapshot = Join-Path $snapshotRoot $timestamp

$filesToCopy = @(
    "/home/pi/.openplotter/openplotter.conf",
    "/home/pi/.signalk/settings.json",
    "/home/pi/.signalk/plugin-config-data/derived-data.json",
    "/home/pi/.signalk/plugin-config-data/signalk-speed-wind-averaging.json",
    "/home/pi/.signalk/plugin-config-data/resources-provider.json",
    "/home/pi/.signalk/plugin-config-data/course-provider.json",
    "/home/pi/.opencpn/opencpn.conf"
)

$optionalFilesToCopy = @(
    "/home/pi/.opencpn/chartlist.dat"
)

function Convert-RemotePathToLocalRelative([string]$remotePath) {
    $trimmed = $remotePath.TrimStart("/")
    return ($trimmed -replace "/", "\")
}

$sshArgs = @("-o", "BatchMode=yes", "-o", "ConnectTimeout=8")
$scpArgs = @("-q", "-o", "BatchMode=yes", "-o", "ConnectTimeout=8")

New-Item -ItemType Directory -Force -Path $currentRoot | Out-Null
New-Item -ItemType Directory -Force -Path $thisSnapshot | Out-Null

$sshProbe = & ssh @sshArgs "$User@$HostName" "echo ok" 2>$null
if ($LASTEXITCODE -ne 0 -or $sshProbe -notmatch "ok") {
    throw "Cannot connect to $User@$HostName over SSH. Pass -HostName with a reachable IP/hostname."
}

foreach ($remotePath in $filesToCopy) {
    $relativeLocal = Convert-RemotePathToLocalRelative $remotePath
    $currentLocal = Join-Path $currentRoot $relativeLocal
    $snapshotLocal = Join-Path $thisSnapshot $relativeLocal

    New-Item -ItemType Directory -Force -Path (Split-Path $currentLocal -Parent) | Out-Null
    New-Item -ItemType Directory -Force -Path (Split-Path $snapshotLocal -Parent) | Out-Null

    & ssh @sshArgs "$User@$HostName" "test -f '$remotePath'" 2>$null
    if ($LASTEXITCODE -ne 0) {
        if ($FailOnMissingFiles) {
            throw "Remote file not found: $remotePath"
        }
        Write-Warning "Skipping missing file: $remotePath"
        continue
    }

    Write-Host "Copying $remotePath"
    & scp @scpArgs "$User@$HostName`:$remotePath" "$currentLocal" | Out-Null
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path $currentLocal)) {
        throw "Failed to copy remote file: $remotePath"
    }

    Copy-Item -Path $currentLocal -Destination $snapshotLocal -Force
}

foreach ($remotePath in $optionalFilesToCopy) {
    $relativeLocal = Convert-RemotePathToLocalRelative $remotePath
    $currentLocal = Join-Path $currentRoot $relativeLocal
    $snapshotLocal = Join-Path $thisSnapshot $relativeLocal

    & ssh @sshArgs "$User@$HostName" "test -f '$remotePath' -a -s '$remotePath'" 2>$null
    if ($LASTEXITCODE -ne 0) {
        Write-Warning "Skipping optional file (missing or empty): $remotePath"
        continue
    }

    $sizeText = & ssh @sshArgs "$User@$HostName" "stat -c %s '$remotePath'" 2>$null
    if ($LASTEXITCODE -ne 0 -or [int64]$sizeText -le 64) {
        Write-Warning "Skipping optional file (too small to be useful): $remotePath"
        continue
    }

    New-Item -ItemType Directory -Force -Path (Split-Path $currentLocal -Parent) | Out-Null
    New-Item -ItemType Directory -Force -Path (Split-Path $snapshotLocal -Parent) | Out-Null

    Write-Host "Copying optional $remotePath"
    & scp @scpArgs "$User@$HostName`:$remotePath" "$currentLocal" | Out-Null
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path $currentLocal)) {
        Write-Warning "Failed to copy optional file: $remotePath"
        continue
    }

    Copy-Item -Path $currentLocal -Destination $snapshotLocal -Force
}

$meta = @(
    "synced_at=$((Get-Date).ToString("o"))",
    "host=$HostName",
    "user=$User",
    "note=Read-only pull. No writes performed on the Pi."
)

$meta | Set-Content -Encoding ASCII (Join-Path $currentRoot "SYNC_INFO.txt")
$meta | Set-Content -Encoding ASCII (Join-Path $thisSnapshot "SYNC_INFO.txt")

Write-Host "Config sync complete."
Write-Host "Current:   $currentRoot"
Write-Host "Snapshot:  $thisSnapshot"

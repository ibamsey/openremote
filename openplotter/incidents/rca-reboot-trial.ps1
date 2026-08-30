# RCA reboot trial with Experiments A+B (boot timeline + PRESERIALCOMMAND).
$Candidates = @('10.0.2.107', '10.0.2.106', 'openplotter.local')
$Trials = 8
$LogFile = "$PSScriptRoot\rca-reboot-trial.log"

function Resolve-PiHost {
    foreach ($h in $Candidates) {
        ssh -T -o ConnectTimeout=5 -o StrictHostKeyChecking=no "pi@$h" 'true' 2>$null | Out-Null
        if ($LASTEXITCODE -eq 0) { return $h }
    }
    return $null
}

function Log($m) {
    $line = "$(Get-Date -Format 'HH:mm:ss') $m"
    Write-Output $line
    Add-Content -Path $LogFile -Value $line
}

Log "=== RCA reboot trial: $Trials reboots (A=timeline B=preserial) ==="

for ($i = 1; $i -le $Trials; $i++) {
    $PiHost = Resolve-PiHost
    if (-not $PiHost) {
        Log "Trial $i RESULT: NO_PI"
        Start-Sleep -Seconds 15
        continue
    }
    Log "--- Trial $i/$Trials host=$PiHost rebooting ---"
    ssh -T -o ConnectTimeout=10 -o StrictHostKeyChecking=no "pi@$PiHost" 'sudo reboot' 2>$null | Out-Null
    Start-Sleep -Seconds 50

    $up = $false
    for ($a = 1; $a -le 35; $a++) {
        $PiHost = Resolve-PiHost
        if ($PiHost) {
            ssh -T -o ConnectTimeout=5 -o StrictHostKeyChecking=no "pi@$PiHost" 'true' 2>$null | Out-Null
            if ($LASTEXITCODE -eq 0) { $up = $true; break }
        }
        Start-Sleep -Seconds 8
    }
    if (-not $up) {
        Log "Trial $i RESULT: SSH_TIMEOUT"
        continue
    }

    Start-Sleep -Seconds 120
    $r = ssh -T -o ConnectTimeout=25 -o StrictHostKeyChecking=no "pi@$PiHost" 'bash /home/pi/trial-check.sh; echo ---; tail -3 /home/pi/wind-health/boot-timeline/preserial.log 2>/dev/null; echo ---; ls -t /home/pi/wind-health/boot-timeline/*timeline.log 2>/dev/null | head -1 | xargs tail -5 2>/dev/null' 2>&1
    Log "Trial $i RESULT: $r"
}

Log "=== RCA trial complete ==="

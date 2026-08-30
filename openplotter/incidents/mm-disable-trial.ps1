# ModemManager disable trial: N cold reboots, wind check after each.
$PiHost = '10.0.2.106'
$Trials = 10
$LogFile = "$PSScriptRoot\mm-disable-trial.log"

function Log($m) {
    $line = "$(Get-Date -Format 'HH:mm:ss') $m"
    Write-Output $line
    Add-Content -Path $LogFile -Value $line
}

Log "=== ModemManager disable trial: $Trials reboots ==="

for ($i = 1; $i -le $Trials; $i++) {
    Log "--- Trial $i/$Trials rebooting ---"
    ssh -T -o ConnectTimeout=10 -o StrictHostKeyChecking=no pi@$PiHost 'sudo reboot' 2>$null | Out-Null
    Start-Sleep -Seconds 45

    $up = $false
    for ($a = 1; $a -le 30; $a++) {
        ssh -T -o ConnectTimeout=5 -o StrictHostKeyChecking=no pi@$PiHost 'true' 2>$null | Out-Null
        if ($LASTEXITCODE -eq 0) { $up = $true; break }
        Start-Sleep -Seconds 8
    }
    if (-not $up) {
        Log "Trial $i RESULT: SSH_TIMEOUT"
        continue
    }

    # Let SignalK finish its slow node startup and open serial ports
    Start-Sleep -Seconds 100
    $r = ssh -T -o ConnectTimeout=25 -o StrictHostKeyChecking=no pi@$PiHost 'bash /home/pi/trial-check.sh' 2>&1
    Log "Trial $i RESULT: $r"
}

Log "=== Trial complete ==="

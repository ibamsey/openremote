# Retry-deploy trial-check.sh to the Pi (survives reboot windows during the trial).
$PiHost = '10.0.2.106'
$Src = "$PSScriptRoot\..\trial-check.sh"
for ($a = 1; $a -le 40; $a++) {
    scp -o ConnectTimeout=5 -o StrictHostKeyChecking=no $Src pi@${PiHost}:/home/pi/trial-check.sh.crlf 2>$null | Out-Null
    if ($LASTEXITCODE -eq 0) {
        ssh -T -o ConnectTimeout=5 -o StrictHostKeyChecking=no pi@$PiHost "tr -d '\015' < /home/pi/trial-check.sh.crlf > /home/pi/trial-check.sh && rm /home/pi/trial-check.sh.crlf && chmod +x /home/pi/trial-check.sh && echo REDEPLOY_OK"
        if ($LASTEXITCODE -eq 0) { exit 0 }
    }
    Start-Sleep -Seconds 6
}
Write-Output "REDEPLOY_FAILED"
exit 1

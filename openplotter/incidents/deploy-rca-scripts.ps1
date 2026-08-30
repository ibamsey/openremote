$files = @('preserial-rca.sh', 'boot-timeline.sh', 'trial-check.sh')
foreach ($f in $files) {
    $p = Join-Path $PSScriptRoot "..\$f"
    $c = [IO.File]::ReadAllText($p) -replace "`r`n", "`n"
    [IO.File]::WriteAllText($p, $c, [Text.UTF8Encoding]::new($false))
}
scp -o StrictHostKeyChecking=no `
    (Join-Path $PSScriptRoot '..\preserial-rca.sh') `
    (Join-Path $PSScriptRoot '..\boot-timeline.sh') `
    (Join-Path $PSScriptRoot '..\trial-check.sh') `
    pi@10.0.2.107:/home/pi/
ssh -T -o StrictHostKeyChecking=no pi@10.0.2.107 @'
chmod +x /home/pi/preserial-rca.sh /home/pi/boot-timeline.sh /home/pi/trial-check.sh
/home/pi/preserial-rca.sh /dev/ttyOP_4
sudo systemctl restart signalk.service
sleep 20
tail -20 /home/pi/wind-health/boot-timeline/preserial.log
bash /home/pi/trial-check.sh
'@

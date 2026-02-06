# WiFi Connection Test Monitor
# Monitors both OpenPlotter WiFi AP logs and ESP32 serial output simultaneously
# Usage: .\tools\monitor_wifi_test.ps1

Write-Host "==========================================" -ForegroundColor Cyan
Write-Host "WiFi Connection Test Monitor" -ForegroundColor Cyan
Write-Host "==========================================" -ForegroundColor Cyan
Write-Host ""

# Check if Pi is reachable
Write-Host "Checking OpenPlotter connectivity..." -ForegroundColor Yellow
$piTest = Test-Connection -ComputerName 10.42.0.1 -Count 1 -Quiet -ErrorAction SilentlyContinue
if (-not $piTest) {
    Write-Host "WARNING: Cannot reach OpenPlotter at 10.42.0.1" -ForegroundColor Red
    Write-Host "Please ensure you're connected to the OpenPlotter network" -ForegroundColor Yellow
    Write-Host ""
}

# Display current AP status
Write-Host "=== Current OpenPlotter AP Status ===" -ForegroundColor Green
ssh pi@10.42.0.1 "nmcli device status | grep -E 'wlan0|wlan1'; echo ''; nmcli connection show 'OpenPlotter-Hotspot' | grep -E 'interface-name|ssid|channel|mode'"
Write-Host ""

# Start ESP32 serial monitor in background
Write-Host "=== Starting ESP32 Serial Monitor ===" -ForegroundColor Green
Write-Host "Serial monitor will run in a separate window..." -ForegroundColor Yellow
Write-Host ""

$serialMonitor = Start-Process -FilePath "pio" -ArgumentList "device", "monitor", "-e", "esp32-s3-devkitc-1", "--filter=direct", "--baud=115200" -WorkingDirectory "C:\Users\ian\projects\OpenRemote" -PassThru -WindowStyle Normal

Write-Host "ESP32 Serial Monitor PID: $($serialMonitor.Id)" -ForegroundColor Cyan
Write-Host ""

# Start OpenPlotter log monitoring
Write-Host "=== Starting OpenPlotter WiFi Log Monitoring ===" -ForegroundColor Green
Write-Host "Monitoring NetworkManager, hostapd, and dnsmasq logs..." -ForegroundColor Yellow
Write-Host "Press Ctrl+C to stop monitoring" -ForegroundColor Yellow
Write-Host ""

# Function to display timestamped logs
function Show-LogEntry {
    param([string]$Service, [string]$Message)
    $timestamp = Get-Date -Format "HH:mm:ss"
    Write-Host "[$timestamp] [$Service] $Message" -ForegroundColor White
}

try {
    # Monitor logs via SSH
    ssh pi@10.42.0.1 @"
        echo "=== NetworkManager Logs ==="
        journalctl -u NetworkManager -f --no-pager -n 0 | while read line; do
            echo "[NM] \$line"
        done &
        
        echo "=== hostapd Logs ==="
        journalctl -u hostapd -f --no-pager -n 0 2>/dev/null | while read line; do
            echo "[HOSTAPD] \$line"
        done &
        
        echo "=== dnsmasq Logs ==="
        journalctl -u dnsmasq -f --no-pager -n 0 2>/dev/null | while read line; do
            echo "[DNSMASQ] \$line"
        done &
        
        echo "=== System Logs (WiFi related) ==="
        journalctl -f --no-pager | grep -i -E 'wlan|wifi|network|esp32|10\.42\.0' | while read line; do
            echo "[SYS] \$line"
        done &
        
        wait
"@
} catch {
    Write-Host "Error monitoring logs: $_" -ForegroundColor Red
} finally {
    # Cleanup: Close serial monitor if still running
    if (-not $serialMonitor.HasExited) {
        Write-Host ""
        Write-Host "Stopping serial monitor..." -ForegroundColor Yellow
        Stop-Process -Id $serialMonitor.Id -Force -ErrorAction SilentlyContinue
    }
    Write-Host ""
    Write-Host "Monitoring stopped." -ForegroundColor Yellow
}

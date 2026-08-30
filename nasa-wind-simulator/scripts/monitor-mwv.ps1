# Monitor MWV on serial port (wrapper for Python script)
param(
    [string]$Port = "COM4",
    [int]$Seconds = 30
)
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
python "$scriptDir\monitor-mwv.py" --port $Port --seconds $Seconds
exit $LASTEXITCODE

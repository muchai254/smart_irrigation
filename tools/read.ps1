# Read COM port output until a marker line appears or timeout.
param([string]$Port = "COM9", [int]$Baud = 9600, [int]$TimeoutSec = 90, [string]$Until = "=== DONE ===")
$sp = New-Object System.IO.Ports.SerialPort $Port, $Baud
$sp.ReadTimeout = 500
$sp.DtrEnable = $true   # resets the Uno so we see output from the start
$sp.Open()
$deadline = (Get-Date).AddSeconds($TimeoutSec)
$buf = ""
try {
  while ((Get-Date) -lt $deadline) {
    $chunk = $sp.ReadExisting()
    if ($chunk) { Write-Host -NoNewline $chunk; $buf += $chunk }
    if ($Until -and $buf.Contains($Until)) { break }
    Start-Sleep -Milliseconds 100
  }
} finally { $sp.Close() }

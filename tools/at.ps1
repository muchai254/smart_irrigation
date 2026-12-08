# AT helper for gsm_bridge. Dot-source it: . .\at.ps1; Open-Modem; Send-AT 'AT+CSQ'; Close-Modem
$script:sp = $null

function Open-Modem([string]$Port = "COM9", [switch]$Reset) {
  $script:sp = New-Object System.IO.Ports.SerialPort $Port, 115200
  $script:sp.DtrEnable = [bool]$Reset   # DTR resets the Uno; off by default to keep the session
  $script:sp.Open()
  if ($Reset) { Wait-For '\[bridge\] (READY|NO MODEM)' 30000 | Out-Null }
}

function Close-Modem { if ($script:sp) { $script:sp.Close(); $script:sp = $null } }

# Read until regex matches or timeout; prints and returns everything received.
function Wait-For([string]$Until, [int]$TimeoutMs = 3000) {
  $buf = ""
  $deadline = (Get-Date).AddMilliseconds($TimeoutMs)
  while ((Get-Date) -lt $deadline) {
    $chunk = $script:sp.ReadExisting()
    if ($chunk) { $buf += $chunk; if ($Until -and $buf -match $Until) { break } }
    else { Start-Sleep -Milliseconds 20 }
  }
  Write-Host $buf.Trim()
  return $buf
}

# Paced writes: SoftwareSerial TX blocks interrupts, so a burst from the PC could drop bytes.
function Write-Paced([string]$Text) {
  foreach ($ch in $Text.ToCharArray()) { $script:sp.Write([string]$ch); Start-Sleep -Milliseconds 2 }
}

function Send-AT([string]$Cmd, [int]$TimeoutMs = 3000, [string]$Until = '\r\n(OK|ERROR|\+CME ERROR[^\r]*)\r\n') {
  Write-Host ">> $Cmd" -ForegroundColor Cyan
  $script:sp.DiscardInBuffer()
  Write-Paced "$Cmd`r"
  return Wait-For $Until $TimeoutMs
}

# Send raw bytes (e.g. after a '>' prompt from AT+CIPSEND).
function Send-Raw([string]$Text, [int]$TimeoutMs = 10000, [string]$Until = 'OK') {
  Write-Host ">> [raw $($Text.Length) bytes]" -ForegroundColor Cyan
  Write-Paced $Text
  return Wait-For $Until $TimeoutMs
}

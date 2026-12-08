# Firebase Realtime DB test over the SIM7600 (HTTPS via the modem's built-in TLS).
# Needs tools\mega_bridge flashed on the Mega. Usage:
#   .\firebase_test.ps1 -FirebaseHost <project>-default-rtdb.firebaseio.com [-Port COM5]
param([Parameter(Mandatory)] [string]$FirebaseHost, [string]$Port = "COM5")

. "$PSScriptRoot\at.ps1"
Open-Modem -Port $Port -Reset   # this Mega clone resets on port open, so wait for [bridge] READY
$script:tx = 0; $script:rx = 0

function Req([string]$Method, [string]$Path, [string]$Body = '') {
  $req = "$Method $Path HTTP/1.1`r`nHost: $FirebaseHost`r`n"
  if ($Body) { $req += "Content-Type: application/json`r`nContent-Length: $($Body.Length)`r`n" }
  $req += "`r`n$Body"
  $p = Send-AT "AT+CCHSEND=0,$($req.Length)" 5000 '>|ERROR'
  if ($p -notmatch '>') { return }
  $script:tx += $req.Length
  $r = Send-Raw $req 30000 '\+CCHRECV: DATA,0,\d+|ERROR|PEER_CLOSED'
  Start-Sleep -Milliseconds 1500
  $extra = $script:sp.ReadExisting(); if ($extra) { Write-Host $extra; $r += $extra }
  foreach ($m in [regex]::Matches($r, '\+CCHRECV: DATA,0,(\d+)')) { $script:rx += [int]$m.Groups[1].Value }
}

try {
  Send-AT 'ATE0' | Out-Null
  Send-AT 'AT+CSSLCFG="sslversion",0,4' | Out-Null   # allow any TLS version
  Send-AT 'AT+CSSLCFG="authmode",0,0' | Out-Null     # no certificate verification
  Send-AT 'AT+CCHSET=0,0' | Out-Null                 # print received data directly
  Send-AT 'AT+CCHSTART' 15000 '\+CCHSTART: \d+|ERROR' | Out-Null
  Send-AT 'AT+CCHSSLCFG=0,0' | Out-Null
  Send-AT "AT+CCHOPEN=0,`"$FirebaseHost`",443,2" 60000 '\+CCHOPEN: 0,\d+|ERROR' | Out-Null
  # print=silent makes Firebase reply 204 with no body, saving data
  Req 'PATCH' '/farm1/live.json?print=silent' '{"m":[1,2,3,4],"t":[20.1,20.2,20.3,20.4],"f":0,"v":0,"valve":0,"ts":{".sv":"timestamp"}}'
  Req 'PUT' '/farm1/cmd/valve.json?print=silent' 'false'
  Req 'GET' '/farm1/cmd/valve.json'
} finally {
  Send-AT 'AT+CCHCLOSE=0' 10000 '\+CCHCLOSE: 0,\d+|ERROR' | Out-Null
  Send-AT 'AT+CCHSTOP' 10000 '\+CCHSTOP: \d+|ERROR' | Out-Null
  Close-Modem
  Write-Host "HTTP bytes: sent $script:tx, received $script:rx"
}

# Smart Irrigation Node

Arduino Mega 2560 + DFRobot DFR0505 SIM7600CE-T 4G shield (Airtel Kenya, APN `internet`).
Reads 4 soil-moisture sensors, 4 DS18B20 soil-temperature probes and a YF-S201 flow sensor,
reports them plus the valve state to Firebase Realtime Database over GSM, and opens/closes
the valve from a Firebase field.

**Status:** each part tested on its own (Stage 2). `farm_node` (integration) is written and compiles; first run on hardware pending.

## farm_node (main sketch)

Every 5 s (`CYCLE_MS` in `config.h`):
1. Reads `/farm1/cmd/valve` from Firebase and switches the relay (`true` = open).
2. Reads the 4 moisture probes, 4 DS18B20 probes and the flow sensor.
3. Prints one CSV line over USB (115200 baud).
4. Sends one HTTPS PATCH that updates `/farm1/live` and adds `/farm1/log/b<boot>_<seq>`.

Offline: it keeps logging over USB (the flow sensor keeps counting) and retries the connection every 30 s.
After 3 failed reconnects it power-cycles the modem. The valve closes if no command has been read for 10 min.

Setup: copy `farm_node/secrets.example.h` to `farm_node/secrets.h` and set `FIREBASE_HOST`.
Calibration placeholders are marked `CALIBRATE` in `farm_node/config.h`.

Data: about 1.5 KB per cycle, so ~25 MB/day at 5 s. Set `VALVE_POLL_EVERY` higher or `CYCLE_MS` longer to cut this.

## Wiring (Mega 2560)

Power: 9–12 V / 2 A adapter on the Mega barrel jack (required; the SIM7600 peaks at ~2 A). Keep USB connected for programming.

| Part | Wire | Mega pin | Notes |
|---|---|---|---|
| GSM shield | mounted on the Mega | — | Uses D7, D8, D12 |
| GSM UART jumper | shield **D7** (module TX) | **19 (RX1)** | Hardware Serial1 |
| GSM UART jumper | shield **D8** (module RX) | **18 (TX1)** | Hardware Serial1 |
| GSM power key | shield-fixed | D12 | Pulse toggles power on/off |
| Moisture 1–4 | signal (AO) | A0, A1, A2, A3 | |
| Moisture 1–4 | VCC | D30 (resistive) or 5V (capacitive) | D30 powers them only while reading |
| Moisture 1–4 | GND | GND | |
| DS18B20 ×4 | yellow (data), all together | D22 | Digital 1-Wire bus, not analog |
| DS18B20 ×4 | red | 5V | Normal (not parasite) power |
| DS18B20 ×4 | black | GND | |
| DS18B20 bus | 4.7 kΩ resistor | between D22 and 5V | One for the whole bus (skip if probes are on breakout boards with their own) |
| YF-S201 flow | yellow (pulse) | D2 | Interrupt pin |
| YF-S201 flow | red / black | 5V / GND | |
| Valve relay | signal (IN) | D24 | Relay VCC/GND to 5V/GND |
| Reserved | — | D7, D8, D12, 18, 19 | Do not use for anything else |

Leave the Mega's own D7/D8 unused (the sketches set them as inputs) so they don't fight the jumpers.

## Folder layout

```
tests/
  test_gsm_serial1/  AT sanity check over Serial1; sets module to 115200 baud
  test_moisture/     raw 0–1023 readings of A0–A3 for DRY/WET calibration
  test_ds18b20/      lists each probe's 64-bit address and temperature
  test_flow/         pulses, L/min and total litres from the YF-S201
  test_relay/        toggles D24 every 3 s (moves the valve!)
tools/
  mega_bridge/       USB <-> Serial1 passthrough, so the PC can drive the modem
  at.ps1             PowerShell helpers: Open-Modem, Send-AT, Send-Raw, Close-Modem
  read.ps1           prints a board's serial output to the console
  firebase_test.ps1  HTTPS PATCH/PUT/GET to Firebase through the modem
```

## Flashing and reading a test (arduino-cli)

```powershell
arduino-cli compile --upload -b arduino:avr:mega:cpu=atmega2560 -p COM5 tests\test_ds18b20
.\tools\read.ps1 -Port COM5 -Baud 115200 -TimeoutSec 15 -Until ''
```

Firebase test (flash `tools\mega_bridge` first):

```powershell
.\tools\firebase_test.ps1 -FirebaseHost <project>-default-rtdb.firebaseio.com -Port COM5
```

## Firebase data layout

```
/farm1/live       {"m":[4 moisture], "t":[4 temps], "f":L/min, "v":litres, "valve":0|1, "ts":server time}
/farm1/cmd/valve  true | false     <- set this in the console to open/close the valve
```

The database is in **test mode (open rules)**: anyone who knows its URL can read and write.
Keep the URL out of a public repo, or add security rules before going public.

## Results so far

- GSM over Serial1 at 115200: SIM ready, registered on Airtel KE (dropped to 2G in the last test; previously 4G).
- Firebase over HTTPS: PATCH/PUT return 204, GET returns the value. ~1.2–1.4 KB per push+poll cycle,
  so ~35–40 MB/day at a 3 s interval. The plan is to replace polling with a Firebase stream for the valve.
- DS18B20: 4 probes found, 25.4–26.0 °C at room temperature. Addresses (T1–T4 labels still to be assigned):
  `28 88 67 57 04 E1 3C 79`, `28 EE EB 57 04 E1 3C E2`, `28 F3 77 57 04 E1 3C 65`, `28 67 1C 57 04 E1 3C 69`
- Moisture: all 4 read ~1020 in air; wet test still to do.
- Flow: 0 at rest; flow/bucket calibration still to do. (Fixed a 4x bug from the old sketch: Hz = pulses x 1000 / ms.)
- Relay: not yet tested.

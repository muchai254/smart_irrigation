// Farm node: every CYCLE_MS read the valve command from Firebase, read all sensors,
// log a CSV line over USB, and push the readings to Firebase (/live + a /log history entry).
#include <EEPROM.h>
#include "config.h"
#include "sensors.h"
#include "modem.h"

static uint16_t bootId;           // increments every power-up; keeps log keys unique across reboots
static unsigned long seq = 0;
static unsigned long lastCycle = 0;
static unsigned long lastConnectTry = 0;
static unsigned long lastValveCmdMs = 0;
static uint8_t connectFailures = 0;
static bool valveOpen = false;

static char rec[320];
static char body[720];
static char resp[512];

static void setValve(bool open) {
  valveOpen = open;
  digitalWrite(RELAY_PIN, open == RELAY_ACTIVE_HIGH ? HIGH : LOW);
}

// Appends a float (or null for NAN) to a JSON buffer; AVR printf has no %f.
static int appendFloat(char *buf, int len, size_t cap, float v, uint8_t decimals) {
  if (isnan(v)) return len + snprintf(buf + len, cap - len, "null");
  char tmp[16];
  dtostrf(v, 1, decimals, tmp);
  return len + snprintf(buf + len, cap - len, "%s", tmp);
}

static void buildRecord(const Readings &r, int csq) {
  int n = snprintf(rec, sizeof(rec), "{\"m\":[%u,%u,%u,%u],\"mr\":[%d,%d,%d,%d],\"t\":[",
                   r.moisturePct[0], r.moisturePct[1], r.moisturePct[2], r.moisturePct[3],
                   r.moistureRaw[0], r.moistureRaw[1], r.moistureRaw[2], r.moistureRaw[3]);
  for (uint8_t i = 0; i < 4; i++) {
    n = appendFloat(rec, n, sizeof(rec), r.tempC[i], 2);
    n += snprintf(rec + n, sizeof(rec) - n, i < 3 ? "," : "],\"f\":");
  }
  n = appendFloat(rec, n, sizeof(rec), r.flowLpm, 3);
  n += snprintf(rec + n, sizeof(rec) - n, ",\"fp\":%lu,\"v\":", r.flowPulses);
  n = appendFloat(rec, n, sizeof(rec), r.totalLitres, 3);
  snprintf(rec + n, sizeof(rec) - n, ",\"valve\":%d,\"csq\":%d,\"up\":%lu,\"ts\":{\".sv\":\"timestamp\"}}",
           valveOpen ? 1 : 0, csq, millis() / 1000);
}

static void logCsv(const Readings &r, int csq, int status) {
  Serial.print(seq);
  Serial.print(',');
  Serial.print(millis() / 1000);
  for (uint8_t i = 0; i < 4; i++) { Serial.print(','); Serial.print(r.moisturePct[i]); }
  for (uint8_t i = 0; i < 4; i++) { Serial.print(','); Serial.print(r.moistureRaw[i]); }
  for (uint8_t i = 0; i < 4; i++) { Serial.print(','); Serial.print(r.tempC[i], 2); }
  Serial.print(','); Serial.print(r.flowLpm, 3);
  Serial.print(','); Serial.print(r.totalLitres, 3);
  Serial.print(','); Serial.print(valveOpen ? 1 : 0);
  Serial.print(','); Serial.print(csq);
  Serial.print(','); Serial.println(status);
}

static void ensureConnected() {
  if (modemConnected() || millis() - lastConnectTry < RECONNECT_EVERY_MS) return;
  lastConnectTry = millis();
  if (connectFailures >= 3) {
    modemPowerCycle();
    connectFailures = 0;
  } else if (!modemAlive()) {
    modemBegin();
  }
  if (modemConnect()) connectFailures = 0;
  else connectFailures++;
}

static void pollValveCommand() {
  int status = modemRequest("GET", DEVICE_PATH "/cmd/valve.json", NULL, resp, sizeof(resp));
  if (status != 200) return;
  const char *b = httpBody(resp);
  if (strncmp(b, "true", 4) == 0) setValve(true);
  else if (strncmp(b, "false", 5) == 0 || strncmp(b, "null", 4) == 0) setValve(false);
  else return;
  lastValveCmdMs = millis();
}

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  setValve(false);  // start closed until Firebase says otherwise

  EEPROM.get(0, bootId);
  bootId++;
  EEPROM.put(0, bootId);

  Serial.println(F("=== Farm node ==="));
  Serial.print(F("boot "));
  Serial.println(bootId);
  sensorsBegin();
  if (modemBegin()) modemConnect();
  lastConnectTry = millis();
  lastValveCmdMs = millis();
  Serial.println(F("seq,up_s,m1%,m2%,m3%,m4%,m1raw,m2raw,m3raw,m4raw,t1,t2,t3,t4,flow_lpm,total_l,valve,csq,http"));
}

void loop() {
  if (millis() - lastCycle < CYCLE_MS) return;
  lastCycle = millis();
  seq++;

  ensureConnected();

  // Command first, so the pushed valve state is the one actually applied
  if (modemConnected() && seq % VALVE_POLL_EVERY == 0) pollValveCommand();
  if (valveOpen && millis() - lastValveCmdMs > VALVE_FAILSAFE_MS) {
    Serial.println(F("[valve] no command for too long, closing (failsafe)"));
    setValve(false);
  }

  Readings r;
  sensorsRead(r);
  int csq = modemSignal();
  buildRecord(r, csq);

  int status = -1;
  if (modemConnected()) {
    // One multi-path PATCH updates /live and adds a history entry; print=silent -> 204, no body
    snprintf(body, sizeof(body), "{\"live\":%s,\"log/b%05u_%07lu\":%s}", rec, bootId, seq, rec);
    status = modemRequest("PATCH", DEVICE_PATH ".json?print=silent", body, resp, sizeof(resp));
  }
  logCsv(r, csq, status);
}

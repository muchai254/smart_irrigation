// Stage 2.1: SIM7600 over Mega hardware Serial1 (jumpers: shield D7 -> 19 RX1, shield D8 -> 18 TX1).
// Finds the module's baud, switches it to 115200 (saved), then runs zero-data checks.
const uint8_t BOOT_PIN = 12;

bool sendAT(const char *cmd, unsigned long timeoutMs, String &reply) {
  while (Serial1.available()) Serial1.read();
  Serial1.print(cmd);
  Serial1.print("\r");
  reply = "";
  unsigned long t = millis();
  while (millis() - t < timeoutMs) {
    while (Serial1.available()) reply += (char)Serial1.read();
    if (reply.endsWith("OK\r\n") || reply.indexOf("ERROR") >= 0) return reply.indexOf("OK") >= 0;
  }
  return false;
}

bool alive(long baud) {
  Serial1.begin(baud);
  delay(50);
  String r;
  for (int i = 0; i < 3; i++) if (sendAT("AT", 500, r)) return true;
  return false;
}

long findBaud() {
  const long BAUDS[] = {115200, 19200, 9600, 57600, 38400};
  for (long b : BAUDS) if (alive(b)) return b;
  return 0;
}

void setup() {
  Serial.begin(115200);
  // Mega D7/D8 sit under the shield's UART pins; keep them high-impedance so the jumpers own the lines.
  pinMode(7, INPUT);
  pinMode(8, INPUT);
  pinMode(BOOT_PIN, OUTPUT);
  digitalWrite(BOOT_PIN, LOW);
  Serial.println("=== GSM Serial1 test ===");

  long baud = findBaud();
  if (!baud) {
    // D12 toggles power, so only pulse when the module is confirmed off.
    Serial.println("No answer, booting via D12...");
    digitalWrite(BOOT_PIN, HIGH);
    delay(1200);
    digitalWrite(BOOT_PIN, LOW);
    unsigned long t = millis();
    while (!baud && millis() - t < 45000) baud = findBaud();
  }
  if (!baud) { Serial.println("NO MODEM - check jumpers/power"); Serial.println("=== DONE ==="); return; }
  Serial.print("Modem found at "); Serial.println(baud);

  String r;
  if (baud != 115200) {
    sendAT("AT+IPR=115200", 500, r);
    if (!alive(115200)) { Serial.println("Failed to switch to 115200"); Serial.println("=== DONE ==="); return; }
    sendAT("AT&W", 1000, r);
    Serial.println("Switched module to 115200 and saved");
  }

  const char *cmds[] = {"ATE0", "ATI", "AT+CPIN?", "AT+CSQ", "AT+CEREG?", "AT+COPS?", "AT+CNSMOD?", "AT+CGDCONT?"};
  for (const char *c : cmds) {
    Serial.print(">> "); Serial.println(c);
    sendAT(c, 5000, r);
    r.trim();
    Serial.println(r);
  }
  Serial.println("=== DONE ===");
}

void loop() {}

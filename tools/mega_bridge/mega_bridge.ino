// USB <-> SIM7600 passthrough on the Mega's hardware Serial1 (jumpers: shield D7 -> 19, D8 -> 18).
const uint8_t BOOT_PIN = 12;

bool modemAlive() {
  for (int i = 0; i < 3; i++) {
    while (Serial1.available()) Serial1.read();
    Serial1.print("AT\r");
    unsigned long t = millis();
    String r;
    while (millis() - t < 500) {
      while (Serial1.available()) r += (char)Serial1.read();
      if (r.indexOf("OK") >= 0) return true;
    }
  }
  return false;
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200);
  pinMode(7, INPUT);
  pinMode(8, INPUT);
  pinMode(BOOT_PIN, OUTPUT);
  digitalWrite(BOOT_PIN, LOW);
  if (!modemAlive()) {
    // D12 toggles power, so only pulse when the module is confirmed off.
    Serial.println("[bridge] modem off, booting via D12");
    digitalWrite(BOOT_PIN, HIGH);
    delay(1200);
    digitalWrite(BOOT_PIN, LOW);
    unsigned long t = millis();
    while (millis() - t < 45000 && !modemAlive()) delay(1000);
  }
  Serial.println(modemAlive() ? "[bridge] READY" : "[bridge] NO MODEM");
}

void loop() {
  while (Serial.available()) Serial1.write(Serial.read());
  while (Serial1.available()) Serial.write(Serial1.read());
}

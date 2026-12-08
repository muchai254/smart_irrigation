// Stage 2.5: toggle the valve relay every 3 s to confirm wiring and which level opens the valve.
const uint8_t RELAY_PIN = 24;

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);
  Serial.println("=== Relay test: note which level opens the valve ===");
}

void loop() {
  static bool level = false;
  level = !level;
  digitalWrite(RELAY_PIN, level);
  Serial.print("D");
  Serial.print(RELAY_PIN);
  Serial.println(level ? " = HIGH" : " = LOW");
  delay(3000);
}

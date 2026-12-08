// Stage 2.2: read 4 soil moisture sensors (A0-A3) for DRY/WET calibration.
const uint8_t SENSOR_PINS[4] = {A0, A1, A2, A3};
const uint8_t POWER_PIN = 30;  // Powers the sensors only while reading (slows probe corrosion)

int getAverageReading(int analogPin, int samples = 20) {
  long total = 0;
  for (int i = 0; i < samples; i++) {
    total += analogRead(analogPin);
    delay(10); // Short gap between samples
  }
  return total / samples;
}

void setup() {
  Serial.begin(115200);
  pinMode(POWER_PIN, OUTPUT);
  digitalWrite(POWER_PIN, LOW);
  Serial.println("=== Moisture test: put probes in DRY then WET soil and note values ===");
  Serial.println("M1\tM2\tM3\tM4");
}

void loop() {
  digitalWrite(POWER_PIN, HIGH);
  delay(500); // Wait for sensors to stabilize
  for (uint8_t i = 0; i < 4; i++) {
    Serial.print(getAverageReading(SENSOR_PINS[i]));
    Serial.print(i < 3 ? '\t' : '\n');
  }
  digitalWrite(POWER_PIN, LOW);
  delay(2000);
}

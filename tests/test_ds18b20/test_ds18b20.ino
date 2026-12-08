// Stage 2.3: scan the DS18B20 bus on D22, print each probe's ROM address and temperature.
// Warm one probe at a time in your hand to map addresses to T1-T4.
#include <OneWire.h>
#include <DallasTemperature.h>

const uint8_t ONE_WIRE_PIN = 22;  // 4.7k pull-up from D22 to 5V

OneWire oneWire(ONE_WIRE_PIN);
DallasTemperature sensors(&oneWire);

void printAddress(const DeviceAddress a) {
  Serial.print("{");
  for (uint8_t i = 0; i < 8; i++) {
    Serial.print("0x");
    if (a[i] < 16) Serial.print('0');
    Serial.print(a[i], HEX);
    if (i < 7) Serial.print(",");
  }
  Serial.print("}");
}

void setup() {
  Serial.begin(115200);
  sensors.begin();
  sensors.setResolution(12);
  Serial.println("=== DS18B20 test ===");
  Serial.print("Devices found: ");
  Serial.println(sensors.getDeviceCount());
  Serial.print("Parasite power: ");
  Serial.println(sensors.isParasitePowerMode() ? "YES (wire VDD to 5V)" : "no");
}

void loop() {
  sensors.requestTemperatures();
  uint8_t n = sensors.getDeviceCount();
  DeviceAddress addr;
  for (uint8_t i = 0; i < n; i++) {
    if (!sensors.getAddress(addr, i)) continue;
    printAddress(addr);
    Serial.print("  ");
    Serial.print(sensors.getTempC(addr), 2);
    Serial.println(" C");
  }
  if (n == 0) Serial.println("No sensors - check D22, pull-up and 5V/GND");
  Serial.println("---");
  delay(2000);
}

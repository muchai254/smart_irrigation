// Sensor reading, combined from tests/test_moisture, test_ds18b20 and test_flow.
#include "sensors.h"
#include "config.h"
#include <OneWire.h>
#include <DallasTemperature.h>

static OneWire oneWire(ONE_WIRE_PIN);
static DallasTemperature dallas(&oneWire);

static volatile unsigned long flowPulses = 0;
static unsigned long totalPulses = 0;
static unsigned long lastFlowMs = 0;

static void onFlowPulse() {
  flowPulses++;
}

static int averageAnalog(uint8_t pin, int samples) {
  long total = 0;
  for (int i = 0; i < samples; i++) {
    total += analogRead(pin);
    delay(5);
  }
  return total / samples;
}

void sensorsBegin() {
  pinMode(MOISTURE_POWER_PIN, OUTPUT);
  digitalWrite(MOISTURE_POWER_PIN, LOW);

  dallas.begin();
  dallas.setResolution(12);
  // Conversion (750 ms at 12-bit) runs in the background between cycles instead of blocking.
  dallas.setWaitForConversion(false);
  dallas.requestTemperatures();

  pinMode(FLOW_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(FLOW_PIN), onFlowPulse, RISING);
  lastFlowMs = millis();
}

void sensorsRead(Readings &r) {
  // Moisture: power on, let the probes settle, average, power off (slows probe corrosion)
  digitalWrite(MOISTURE_POWER_PIN, HIGH);
  delay(200);
  for (uint8_t i = 0; i < 4; i++) {
    int raw = averageAnalog(MOISTURE_PINS[i], 10);
    r.moistureRaw[i] = raw;
    r.moisturePct[i] = constrain(map(raw, MOISTURE_DRY[i], MOISTURE_WET[i], 0, 100), 0, 100);
  }
  digitalWrite(MOISTURE_POWER_PIN, LOW);

  // Temperatures: collect the conversion started last cycle, then start the next one
  for (uint8_t i = 0; i < 4; i++) {
    float c = dallas.getTempC(TEMP_ADDR[i]);
    r.tempC[i] = (c == DEVICE_DISCONNECTED_C) ? NAN : c + TEMP_OFFSET[i];
  }
  dallas.requestTemperatures();

  // Flow: take a consistent snapshot of the pulse counter
  unsigned long now = millis();
  noInterrupts();
  unsigned long pulses = flowPulses;
  flowPulses = 0;
  interrupts();
  unsigned long elapsed = now - lastFlowMs;
  lastFlowMs = now;
  totalPulses += pulses;

  r.flowPulses = pulses;
  r.flowLpm = elapsed ? (pulses * 60000.0 / elapsed) / FLOW_PULSES_PER_LITRE : 0;
  r.totalLitres = totalPulses / FLOW_PULSES_PER_LITRE;
}

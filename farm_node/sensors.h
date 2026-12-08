#pragma once
#include <Arduino.h>

struct Readings {
  int moistureRaw[4];
  uint8_t moisturePct[4];
  float tempC[4];             // NAN if a probe is missing
  unsigned long flowPulses;   // pulses since the previous read
  float flowLpm;              // average flow since the previous read
  float totalLitres;          // since boot
};

void sensorsBegin();
void sensorsRead(Readings &r);

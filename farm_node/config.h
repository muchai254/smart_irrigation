// Farm node settings. Values marked CALIBRATE are placeholders until the Stage 2 tests are done.
#pragma once
#include <Arduino.h>
#include "secrets.h"  // FIREBASE_HOST (gitignored; copy secrets.example.h to secrets.h)

// ---- Timing ----
const unsigned long CYCLE_MS = 5000;              // read + log + push interval
const uint8_t VALVE_POLL_EVERY = 1;               // read the valve command every N cycles
const unsigned long VALVE_FAILSAFE_MS = 600000UL; // close the valve if no command read for 10 min
const unsigned long RECONNECT_EVERY_MS = 30000;   // retry interval while offline

// ---- Firebase ----
#define DEVICE_PATH "/farm1"  // live data at /farm1/live, history at /farm1/log, command at /farm1/cmd/valve

// ---- GSM (DFR0505 shield on Serial1 via jumpers: shield D7 -> 19, shield D8 -> 18) ----
#define APN "internet"  // Airtel Kenya
const uint8_t MODEM_BOOT_PIN = 12;
const long MODEM_BAUD = 115200;

// ---- Soil moisture ----
const uint8_t MOISTURE_PINS[4] = {A0, A1, A2, A3};
const uint8_t MOISTURE_POWER_PIN = 30;  // powers probes only while reading
// CALIBRATE: raw reading in dry soil (0 %) and in water / saturated soil (100 %).
const int MOISTURE_DRY[4] = {1020, 1020, 1020, 1020};
const int MOISTURE_WET[4] = {300, 300, 300, 300};

// ---- DS18B20 soil temperature (1-Wire bus, 4.7k pull-up to 5V) ----
const uint8_t ONE_WIRE_PIN = 22;
// CALIBRATE: reorder so row 0 is the probe you call T1, etc. (warm each in your hand to identify).
const uint8_t TEMP_ADDR[4][8] = {
  {0x28, 0x88, 0x67, 0x57, 0x04, 0xE1, 0x3C, 0x79},
  {0x28, 0xEE, 0xEB, 0x57, 0x04, 0xE1, 0x3C, 0xE2},
  {0x28, 0xF3, 0x77, 0x57, 0x04, 0xE1, 0x3C, 0x65},
  {0x28, 0x67, 0x1C, 0x57, 0x04, 0xE1, 0x3C, 0x69},
};
const float TEMP_OFFSET[4] = {0, 0, 0, 0};  // optional per-probe correction in degC

// ---- YF-S201 flow sensor ----
const uint8_t FLOW_PIN = 2;  // interrupt pin
// CALIBRATE: nominal 450 pulses/L (7.5 Hz per L/min); replace with the bucket-test result.
const float FLOW_PULSES_PER_LITRE = 450.0;

// ---- Valve relay ----
const uint8_t RELAY_PIN = 24;
const bool RELAY_ACTIVE_HIGH = true;  // CALIBRATE: confirm with tests/test_relay

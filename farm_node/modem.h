#pragma once
#include <Arduino.h>

bool modemBegin();       // make sure the SIM7600 is on and answering (boots it via D12 if needed)
bool modemAlive();
void modemPowerCycle();
bool modemConnect();     // wait for registration, start TLS, open session 0 to FIREBASE_HOST:443
bool modemConnected();
void modemDisconnect();
int modemSignal();       // CSQ 0-31, 99 = unknown, -1 = no answer

// HTTPS request on the open session. Writes the raw HTTP reply (headers + body) into resp.
// Returns the HTTP status code, or -1 on failure (the session is then marked closed).
int modemRequest(const char *method, const char *path, const char *body, char *resp, size_t respSize);
const char *httpBody(const char *resp);  // pointer to the body inside a reply, or ""

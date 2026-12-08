// SIM7600 over Serial1: HTTPS to Firebase using the modem's own TLS stack (AT+CCH*).
// Same command sequence as tools/firebase_test.ps1.
#include "modem.h"
#include "config.h"

#define MODEM Serial1

static bool connected = false;

// Rolling window of the latest modem bytes, so replies can be matched without storing them.
static char win[64];
static uint8_t winLen = 0;

static void winPush(char c) {
  if (winLen == sizeof(win) - 1) {
    memmove(win, win + 1, winLen - 1);
    winLen--;
  }
  win[winLen++] = c;
  win[winLen] = 0;
}

static bool winEnds(const char *tok) {
  size_t n = strlen(tok);
  return winLen >= n && strcmp(win + winLen - n, tok) == 0;
}

static void flushInput() {
  while (MODEM.available()) MODEM.read();
  winLen = 0;
  win[0] = 0;
}

// Returns 1 if a matched, 2 if b matched, 0 on timeout.
static uint8_t waitFor(const char *a, const char *b, unsigned long ms) {
  unsigned long t = millis();
  while (millis() - t < ms) {
    while (MODEM.available()) {
      char c = MODEM.read();
      winPush(c);
      if (c == '\n' && strstr(win, "PEER_CLOSED")) connected = false;
      if (winEnds(a)) return 1;
      if (b && winEnds(b)) return 2;
    }
  }
  return 0;
}

static int readChar(unsigned long ms) {
  unsigned long t = millis();
  while (millis() - t < ms) {
    if (MODEM.available()) return MODEM.read();
  }
  return -1;
}

// Reads a decimal number terminated by any non-digit.
static long readNumber(unsigned long ms) {
  long v = 0;
  bool any = false;
  for (;;) {
    int c = readChar(ms);
    if (c >= '0' && c <= '9') {
      v = v * 10 + (c - '0');
      any = true;
    } else {
      return any ? v : -1;
    }
  }
}

static uint8_t at(const char *cmd, const char *ok = "OK\r\n", const char *err = "ERROR", unsigned long ms = 2000) {
  flushInput();
  MODEM.print(cmd);
  MODEM.print('\r');
  return waitFor(ok, err, ms);
}

bool modemAlive() {
  for (int i = 0; i < 3; i++) {
    if (at("AT", "OK\r\n", "ERROR", 500) == 1) return true;
  }
  return false;
}

bool modemBegin() {
  MODEM.begin(MODEM_BAUD);
  // Mega D7/D8 sit under the shield's UART pins; keep them high-impedance so the jumpers own the lines.
  pinMode(7, INPUT);
  pinMode(8, INPUT);
  pinMode(MODEM_BOOT_PIN, OUTPUT);
  digitalWrite(MODEM_BOOT_PIN, LOW);
  if (modemAlive()) return true;

  // D12 toggles power, so only pulse when the module is confirmed off.
  Serial.println(F("[modem] off, booting via D12"));
  digitalWrite(MODEM_BOOT_PIN, HIGH);
  delay(1200);
  digitalWrite(MODEM_BOOT_PIN, LOW);
  unsigned long t = millis();
  while (millis() - t < 45000) {
    if (modemAlive()) return true;
    delay(1000);
  }
  return false;
}

void modemPowerCycle() {
  Serial.println(F("[modem] power cycling"));
  connected = false;
  if (modemAlive()) {
    digitalWrite(MODEM_BOOT_PIN, HIGH);  // pulse while on = power off
    delay(3000);
    digitalWrite(MODEM_BOOT_PIN, LOW);
    delay(8000);
  }
  modemBegin();
}

bool modemConnect() {
  connected = false;
  at("ATE0");

  // Registered = ,1 (home) or ,5 (roaming); allow up to ~60 s
  bool registered = false;
  for (int i = 0; i < 30 && !registered; i++) {
    registered = at("AT+CREG?", ",1\r\n", ",5\r\n", 1000) != 0;
    if (!registered) delay(1000);
  }
  if (!registered) {
    Serial.println(F("[modem] not registered"));
    return false;
  }

  at("AT+CGDCONT=1,\"IP\",\"" APN "\"");
  at("AT+CSSLCFG=\"sslversion\",0,4");  // allow any TLS version
  at("AT+CSSLCFG=\"authmode\",0,0");    // no certificate verification
  at("AT+CCHSET=0,0");                   // print received data directly
  at("AT+CCHSTART", "+CCHSTART: 0", "ERROR", 15000);  // ERROR here just means already started
  at("AT+CCHSSLCFG=0,0");
  // The modem keeps a session open across a Mega reset, so close any leftover one first.
  at("AT+CCHCLOSE=0", "+CCHCLOSE: 0,", "ERROR", 5000);

  if (at("AT+CCHOPEN=0,\"" FIREBASE_HOST "\",443,2", "+CCHOPEN: 0,", "ERROR", 60000) == 1) {
    connected = (readChar(2000) == '0');
  }
  Serial.println(connected ? F("[modem] TLS session open") : F("[modem] TLS open failed"));
  return connected;
}

bool modemConnected() {
  return connected;
}

void modemDisconnect() {
  at("AT+CCHCLOSE=0", "+CCHCLOSE: 0,", "ERROR", 5000);
  at("AT+CCHSTOP", "+CCHSTOP: ", "ERROR", 5000);
  connected = false;
}

int modemSignal() {
  if (at("AT+CSQ", "+CSQ: ", "ERROR", 1000) != 1) return -1;
  return readNumber(500);
}

// Reads len bytes of a +CCHRECV chunk, keeping what fits in dst.
static size_t readChunk(char *dst, size_t cap, size_t used, long len) {
  for (long i = 0; i < len; i++) {
    int c = readChar(3000);
    if (c < 0) break;
    if (used < cap - 1) dst[used++] = c;
  }
  dst[used] = 0;
  return used;
}

int modemRequest(const char *method, const char *path, const char *body, char *resp, size_t respSize) {
  resp[0] = 0;
  if (!connected) return -1;

  size_t bodyLen = body ? strlen(body) : 0;
  char head[200];
  int headLen = snprintf(head, sizeof(head), "%s %s HTTP/1.1\r\nHost: %s\r\n", method, path, FIREBASE_HOST);
  if (body) headLen += snprintf(head + headLen, sizeof(head) - headLen, "Content-Length: %u\r\n", (unsigned)bodyLen);
  headLen += snprintf(head + headLen, sizeof(head) - headLen, "\r\n");

  char cmd[32];
  snprintf(cmd, sizeof(cmd), "AT+CCHSEND=0,%u", (unsigned)(headLen + bodyLen));
  if (at(cmd, ">", "ERROR", 5000) != 1) {
    connected = false;
    return -1;
  }
  MODEM.write(head, headLen);
  if (bodyLen) MODEM.write(body, bodyLen);

  // Reply arrives as: OK ... +CCHRECV: DATA,0,<len>\r\n<len bytes>
  if (waitFor("+CCHRECV: DATA,0,", "ERROR", 30000) != 1) {
    connected = false;
    return -1;
  }
  size_t used = readChunk(resp, respSize, 0, readNumber(1000));
  // A reply can be split across several chunks; collect any that follow straight away.
  while (waitFor("+CCHRECV: DATA,0,", NULL, 300) == 1) {
    used = readChunk(resp, respSize, used, readNumber(1000));
  }

  if (strncmp(resp, "HTTP/1.1 ", 9) != 0) return -1;
  return atoi(resp + 9);
}

const char *httpBody(const char *resp) {
  const char *p = strstr(resp, "\r\n\r\n");
  return p ? p + 4 : "";
}

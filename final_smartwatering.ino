// ===============================================================
//  SMART PLANT MONITORING & AUTOMATIC WATERING  (v2 - final)
//  ESP32 Dev Module + resistive soil sensor + 5V relay + 5V pump + buzzer
//
//  WIRING
//   Soil sensor : VCC -> 3V3 | GND -> GND | AO -> GPIO34
//   Relay       : VCC -> 5V/VIN | GND -> GND | IN -> GPIO26
//                 pump power: adapter red -> COM, pump red -> the terminal
//                 that stays SILENT when the relay is OFF
//   Buzzer      : S pin -> GPIO27 | middle pin -> 3V3 | "-" pin -> GND
// ===============================================================

#define SOIL_SENSOR 34
#define RELAY_PIN   26
#define BUZZER_PIN  27

// 3-pin active buzzer module (S / middle / -): HIGH = beep.
// If your buzzer beeps when it should be silent (or the opposite),
// swap these two values.
#define BUZZER_ON   HIGH
#define BUZZER_OFF  LOW

// ---------------- SOIL ZONES (higher value = DRIER) ----------------
// Based on your readings. Tune these after watching your own plant.
const int SOAKING_LIMIT    = 1200;   // <= 1200  : SOAKING
const int WET_LIMIT        = 2200;   // <= 2200  : WET
const int DAMP_LIMIT       = 3000;   // <= 3000  : DAMP (moist, healthy)
const int LITTLE_WET_LIMIT = 3500;   // <= 3500  : A LITTLE WET (getting dry)
const int DRY_LIMIT        = 3900;   // <= 3900  : DRY
                                     //  > 3900  : VERY DRY

// Watering starts only when the reading is ABOVE this value
// (i.e. soil is "a little wet", dry or very dry). Damp or wetter = no water.
const int WATER_START_ABOVE = DAMP_LIMIT;

// ---------------- PUMP TIMING ----------------
const int PUMP_TIME_VERY_DRY  = 1000;  // ms
const int PUMP_TIME_DRY       = 800;   // ms
const int PUMP_TIME_LITTLE    = 500;   // ms
const unsigned long SOAK_TIME = 15000; // ms wait for water to spread (use 20000 for quick demos)
const int MAX_PULSES          = 3;     // pulses before lockout

// ---------------- SENSOR GLITCH FILTER ----------------
// Your sensor sometimes jumps to 4095 for one reading. Before watering,
// the soil must look dry on CONFIRM_READS readings in a row.
const int CONFIRM_READS = 3;
const int CONFIRM_GAP   = 2000;  // ms between confirm readings

int  wateringAttempts = 0;
bool lockoutAlerted   = false;   // so the lockout alarm sounds only once

// ---------------- RELAY (active-LOW module, 3.3V ESP32) ----------------
void pumpOff() {
  pinMode(RELAY_PIN, INPUT);        // release pin -> relay OFF
}

void pumpOn() {
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);     // pull LOW -> relay ON
}

// ---------------- BUZZER ----------------
void beep(int ms) {
  digitalWrite(BUZZER_PIN, BUZZER_ON);
  delay(ms);
  digitalWrite(BUZZER_PIN, BUZZER_OFF);
}

void beepTimes(int times, int onMs, int offMs) {
  for (int i = 0; i < times; i++) {
    beep(onMs);
    if (i < times - 1) delay(offMs);
  }
}

// ---------------- SOIL ----------------
int readMoisture() {
  long total = 0;
  for (int i = 0; i < 15; i++) {
    total += analogRead(SOIL_SENSOR);
    delay(30);
  }
  return total / 15;
}

const char* zoneName(int m) {
  if (m <= SOAKING_LIMIT)    return "SOAKING";
  if (m <= WET_LIMIT)        return "WET";
  if (m <= DAMP_LIMIT)       return "DAMP";
  if (m <= LITTLE_WET_LIMIT) return "A LITTLE WET";
  if (m <= DRY_LIMIT)        return "DRY";
  return "VERY DRY";
}

int pulseTimeFor(int m) {
  if (m > DRY_LIMIT)        return PUMP_TIME_VERY_DRY;
  if (m > LITTLE_WET_LIMIT) return PUMP_TIME_DRY;
  return PUMP_TIME_LITTLE;
}

// Returns true only if soil needs water on several readings in a row.
// 'lowest' starts as the first reading and ends as the least-dry reading,
// which is then used to choose the pulse length (so one glitch can't
// cause a long pulse).
bool confirmNeedsWater(int &lowest) {
  for (int i = 1; i < CONFIRM_READS; i++) {
    delay(CONFIRM_GAP);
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

// ---------------- SETUP ----------------
void setup() {
  Serial.begin(115200);

  pumpOff();                                // pump OFF at startup
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, BUZZER_OFF);

  analogReadResolution(12);                 // 0 - 4095

  Serial.println();
  Serial.println("SMART PLANT WATERING SYSTEM");
  Serial.println("Pump OFF - System Ready");

  beep(150);                                // startup beep = buzzer works
  delay(2000);
}

// ---------------- LOOP ----------------
void loop() {
  pumpOff();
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

    Serial.println("PUMP OFF - NO WATERING NEEDED");
    delay(5000);
    return;
  }

  // ===== SOIL NEEDS WATER (a little wet / dry / very dry) =====

  // Lockout: too many pulses without improvement
  if (wateringAttempts >= MAX_PULSES) {
    pumpOff();
    Serial.println("MAX WATERING LIMIT REACHED");
    Serial.println("PUMP LOCKED OFF - check water tank / tube / sensor");

    if (!lockoutAlerted) {
      beepTimes(3, 600, 300);               // 3 long beeps = needs attention
      lockoutAlerted = true;
    }
    delay(5000);
    return;
  }

  // Make sure it's not just a one-off sensor jump
  int lowest = moisture;
  if (!confirmNeedsWater(lowest)) {
    Serial.println("Unstable reading - ignored (no watering)");
    delay(3000);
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

  pumpOn();
  delay(pulseMs);
  pumpOff();

  Serial.println("PUMP OFF - SOIL SOAKING");
  delay(SOAK_TIME);
}
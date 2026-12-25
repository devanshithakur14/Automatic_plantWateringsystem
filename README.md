# 🌱 Smart Plant Monitoring & Automatic Watering System (Wi-Fi Version)

An **ESP32-based IoT system** that waters a potted plant automatically and shows its status on a **live web dashboard** over Wi-Fi. It reads a soil-moisture sensor, classifies the soil into six levels and waters the plant in **short pulses** through a relay-switched mini pump. A soak delay, a glitch filter and a 3-pulse lockout protect the plant from over-watering, and a buzzer reports what the system is doing.

![Smart Plant Watering System prototype](images/project_photo.jpg)

*The prototype: ESP32 on a breadboard, buzzer module, 5V relay module, water container with a 5V mini DC pump, and the soil sensor in the plant pot.*

---

## ✨ Features

- **Live web dashboard** served by the ESP32: open it from any phone or laptop on the same Wi-Fi
- Soil moisture classified into **six levels**: Soaking, Wet, Damp, A Little Wet, Dry, Very Dry
- **Pulse watering**: the pump runs for 500, 800 or 1000 ms depending on how dry the soil is
- **Soak delay** of 40 s after each pulse, so the water can spread before the next reading
- **Glitch filter**: the soil must look dry on 3 readings in a row before the pump starts
- **Lockout** after 3 pulses if the soil is still dry (empty tank, blocked tube or faulty sensor), with a **Reset** button on the dashboard
- **Buzzer alerts** for start-up, watering, success and lockout
- Watering keeps working even if the Wi-Fi is down (it reconnects automatically)

---

## 📌 Project status

- [x] Soil sensing, six-level classification, relay-switched pump and buzzer alerts built and tested on the prototype (see [`smart_plant_watering_basic`](smart_plant_watering_basic/smart_plant_watering_basic.ino))
- [ ] Wi-Fi dashboard ([`smart_plant_watering_wifi`](smart_plant_watering_wifi/smart_plant_watering_wifi.ino)) tested on the hardware

---

## ⚙️ How it works

1. **Start-up:** the pump is forced OFF, the buzzer beeps once, the ESP32 connects to Wi-Fi and starts the web server.
2. **Read:** the ESP32 averages 15 readings from the soil sensor (12-bit ADC, 0 to 4095). A **higher value means drier soil**.
3. **Decide:**
   - Soil **damp or wetter** (reading of 3000 or less): the pump stays OFF and the pulse counter resets.
   - Soil **drier than damp:** the reading must be confirmed twice more, 2 s apart.
4. **Water:** a short beep, then **one pump pulse**.
5. **Soak:** the system waits **40 s**, then measures again.
6. **Protect:** after **3 pulses** without improvement, the pump is locked OFF until the soil reads damp or wetter (or you press **Reset** on the dashboard).
7. **Report:** while it waits and measures, the ESP32 keeps answering the dashboard, so the page stays live.

![Flow chart](images/flow_chart.png)

### Soil levels

| Sensor reading | Soil level | Pump action |
|---|---|---|
| up to 1200 | SOAKING | OFF |
| 1201 to 2200 | WET | OFF |
| 2201 to 3000 | DAMP | OFF |
| 3001 to 3500 | A LITTLE WET | 500 ms pulse |
| 3501 to 3900 | DRY | 800 ms pulse |
| above 3900 | VERY DRY | 1000 ms pulse |

### Buzzer signals

| Event | Sound |
|---|---|
| Power on / reset | 1 beep (150 ms) |
| Before every watering pulse | 1 short beep (100 ms) |
| Soil OK again after watering | 2 short beeps |
| Pump locked out (once) | 3 long beeps (600 ms each) |

### Timings

| Step | Time |
|---|---|
| One sensor reading (15 samples) | about 0.45 s |
| Dryness confirmation | about 5 s |
| Pump pulse | 0.5 / 0.8 / 1 s |
| Soak wait | 40 s |
| Check interval when soil is fine | about 5.5 s |
| One full watering cycle | about 46 s |
| Dashboard refresh | every 2 s |

---

## 📱 Web dashboard

The dashboard shows:

- Soil moisture as a percentage with a colour bar, and the soil level name
- Pump state (ON / OFF) and current status (for example "Watering" or "Soaking")
- Watering pulses used (for example 2 / 3) and time since the last watering
- Raw sensor value, Wi-Fi signal strength and uptime
- A red alert and a **Reset lockout** button when the pump is locked off

| Address | Method | What it does |
|---|---|---|
| `/` | GET | The dashboard page |
| `/status` | GET | Live data as JSON |
| `/reset` | POST | Clears the pump lockout |

> 📸 After you test it, add a screenshot of the dashboard as `images/dashboard_screenshot.png` and show it here.

---

## 🧰 Hardware

| Component | Purpose |
|---|---|
| ESP32 DevKit V1 | Main controller with built-in Wi-Fi |
| Resistive soil-moisture sensor (LM393 module) | Measures soil dryness |
| 5V single-channel relay module (active-LOW) | Switches the pump |
| 5V mini submersible pump + tube | Delivers the water |
| 5V 2A power adapter | Separate supply for the pump |
| Active buzzer module (3-pin) | Audible alerts |
| Breadboard, jumper wires, USB cable, water container | Assembly |

---

## 🔌 Pin diagram

![Pin diagram](images/pin_diagram.png)

| Component pin | Connected to |
|---|---|
| Soil sensor VCC | ESP32 3V3 |
| Soil sensor GND | ESP32 GND |
| Soil sensor AO | ESP32 **GPIO34** |
| Relay VCC | ESP32 VIN / 5V |
| Relay GND | ESP32 GND |
| Relay IN | ESP32 **GPIO26** |
| Relay COM | Adapter + (5V) |
| Relay **NO** | Pump + (red wire) |
| Pump - | Adapter - (GND) |
| Buzzer S | ESP32 **GPIO27** |
| Buzzer middle pin | ESP32 3V3 |
| Buzzer - | ESP32 GND |

**Important notes**

- Connect the pump to the relay's **Normally Open (NO)** terminal, the one that stays open when the relay is OFF. On the wrong terminal the pump runs all the time.
- The pump uses its **own 5V 2A adapter**; do not power it from the ESP32.
- The relay module is active-LOW and runs on 5V, while the ESP32 signal is 3.3V. The code therefore **releases the pin** (input mode) for OFF and pulls it **LOW** only for ON.
- The soil sensor is on **GPIO34 (ADC1)**, which keeps working while Wi-Fi is on.
- Always keep the pump **inside water**, and keep the adapter unplugged while changing wires.

---

## 💻 Software setup

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Add the **ESP32 board package** (Boards Manager, search "esp32" by Espressif). The `WiFi`, `WebServer` and `ESPmDNS` libraries come with it, so nothing else is needed.
3. Select **ESP32 Dev Module** as the board.
4. Open [`smart_plant_watering_wifi/smart_plant_watering_wifi.ino`](smart_plant_watering_wifi/smart_plant_watering_wifi.ino).
5. Enter your Wi-Fi details near the top of the sketch:
   ```cpp
   const char* WIFI_SSID = "YOUR_WIFI_NAME";
   const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
   ```
6. Connect the ESP32 by USB, choose the port and click **Upload**.
7. Open the **Serial Monitor** at **115200 baud** and wait for the line `Wi-Fi connected. Open this on your phone: http://192.168.x.x`.
8. Open that address in a browser on a phone or laptop connected to the **same Wi-Fi**. You can also try `http://smartplant.local`.

> **Wi-Fi tips:** the ESP32 supports **2.4 GHz only**. If your college Wi-Fi blocks device-to-device traffic, use your phone's **hotspot** instead (on an iPhone, turn on "Maximize Compatibility").

> **Security:** the dashboard has no password and works only on the local network. Never upload your real Wi-Fi name and password to GitHub; keep the placeholders in the code.

### Settings you can change (top of the sketch)

| Setting | Default | Meaning |
|---|---|---|
| `SOAKING_LIMIT`, `WET_LIMIT`, `DAMP_LIMIT`, `LITTLE_WET_LIMIT`, `DRY_LIMIT` | 1200, 2200, 3000, 3500, 3900 | Soil level limits (calibrate for your soil) |
| `WATER_START_ABOVE` | `DAMP_LIMIT` | Watering starts above this reading |
| `PUMP_TIME_VERY_DRY` / `DRY` / `LITTLE` | 1000 / 800 / 500 ms | Pulse lengths |
| `SOAK_TIME` | 40000 ms | Wait after each pulse |
| `MAX_PULSES` | 3 | Pulses before lockout |
| `BUZZER_ON` / `BUZZER_OFF` | `HIGH` / `LOW` | Swap if your buzzer is inverted |

---

## 📟 Sample Serial Monitor output

```text
Moisture Reading: 4095  ->  VERY DRY
  Confirm reading 1: 4095
  Confirm reading 2: 4095
VERY DRY SOIL - WATERING PULSE 2 (1000 ms)
PUMP OFF - SOIL SOAKING
Moisture Reading: 4095  ->  VERY DRY
  Confirm reading 1: 4095
  Confirm reading 2: 4095
VERY DRY SOIL - WATERING PULSE 3 (1000 ms)
PUMP OFF - SOIL SOAKING
Moisture Reading: 1712  ->  WET
Soil is good now - watering done
PUMP OFF - NO WATERING NEEDED
```

---

## 📊 Results (measured on the prototype)

| Soil condition | Sensor reading | Level |
|---|---|---|
| Probe in dry soil or in air | 4095 | VERY DRY |
| Water spreading after a pulse | about 2600 to 3150 | DAMP to A LITTLE WET |
| After watering | about 1700 to 1850 | WET |

In tests, the reading fell from **4095 (dry) to about 1700-1850 (wet)** after one to three pulses, and the pump then stayed OFF.

---

## 🛠️ Troubleshooting

| Problem | Likely cause and fix |
|---|---|
| Pump runs all the time | Pump is on the wrong relay terminal. Move it to the **NO** terminal. |
| Dashboard does not open | Phone and ESP32 must be on the same **2.4 GHz** network. Try your phone hotspot. |
| "Wi-Fi NOT connected" in Serial Monitor | Check the name and password. The ESP32 keeps retrying every 30 s. |
| No beep at start-up | Check buzzer wiring (S to GPIO27), or swap `BUZZER_ON` and `BUZZER_OFF`. |
| Reading jumps to 4095 in wet soil | Loose sensor wire or poor probe contact. Press the jumpers in firmly. |
| Pump locks out too early | Increase `SOAK_TIME` and re-calibrate the soil limits. |

---

## 🚀 Future scope

- Cloud dashboard with graphs and history (for example ThingSpeak or Blynk)
- Phone alerts when the pump locks out or the tank is empty
- Water-level sensor for the tank
- Capacitive soil sensor (no probe corrosion)
- Password protection for the dashboard, and support for several plants

---

## 📁 Repository structure

```
├── README.md
├── images/
│   ├── project_photo.jpg
│   ├── pin_diagram.png
│   └── flow_chart.png
├── smart_plant_watering_wifi/
│   └── smart_plant_watering_wifi.ino    (Wi-Fi dashboard version)
└── smart_plant_watering_basic/
    └── smart_plant_watering_basic.ino   (basic version without Wi-Fi)
```

# ESP32 Wi-Fi weather station

**University project · German Jordanian University · May 2025**

An ESP32 that measures **temperature and humidity** with a DHT22 sensor, shows them on a **16×2 I2C LCD**, and
serves them as a small **web dashboard** over Wi-Fi, so the room can be checked from any phone or laptop on the
same network. Between readings it goes into **light sleep** to save power.

Project page: **[laithbastoni.com/projects/esp32-sensor-network](https://www.laithbastoni.com/projects/esp32-sensor-network/)**

---

## Contents

* [What it does](#what-it-does)
* [Hardware](#hardware)
* [How the firmware works](#how-the-firmware-works)
* [Setup](#setup)
* [Repository structure](#repository-structure)
* [Design notes and known limitations](#design-notes-and-known-limitations)
* [Next steps](#next-steps)

## What it does

* Reads temperature (°C) and relative humidity (%) from a DHT22 on GPIO 4.
* Shows both values on a 16×2 LCD (`T:23.4°C` / `H:41.2%`). If no LCD is found, it keeps running without one.
* Scans the I2C bus at start-up and finds the LCD at `0x27` or `0x3F` by itself.
* Connects to Wi-Fi and runs an HTTP server on port 80. Opening the board's IP address in a browser shows a
  mobile-friendly page with the latest reading that refreshes itself every 30 seconds.
* Throws away failed sensor reads (`NaN`) instead of showing or serving them.
* Saves power: after each serving window it switches off the LCD backlight and Wi-Fi, sleeps 10 s in light
  sleep, then wakes up, reconnects and measures again.
* Logs every step to the serial monitor (115200 baud): I2C scan, Wi-Fi status and IP, readings, sleep/wake.

## Hardware

| Part | Purpose |
|---|---|
| ESP32 DevKit (ESP32-WROOM-32) | microcontroller with built-in Wi-Fi |
| DHT22 (AM2302) | temperature and humidity sensor, single-wire protocol |
| 16×2 character LCD with PCF8574 I2C backpack | local display |
| 10 kΩ resistor | pull-up on the DHT22 data line |
| breadboard, jumper wires, USB cable | |

Pin assignment and a wiring sketch: **[docs/wiring.md](docs/wiring.md)**

| Signal | ESP32 pin |
|---|---|
| DHT22 data | GPIO 4 |
| I2C SDA (LCD) | GPIO 23 |
| I2C SCL (LCD) | GPIO 22 |

## How the firmware works

```mermaid
flowchart TD
    A[Power on] --> B[Serial 115200, I2C on GPIO 23/22 at 100 kHz]
    B --> C{I2C scan finds LCD<br/>at 0x27 or 0x3F?}
    C -- yes --> D[Init LCD, test message]
    C -- no --> E[Run without display]
    D --> F[Start DHT22, connect Wi-Fi<br/>up to 30 tries]
    E --> F
    F --> G[Start web server on port 80]
    G --> H[Read temperature + humidity]
    H --> I{Valid reading?}
    I -- no --> J[Show 'Sensor Error', wait 2 s] --> H
    I -- yes --> K[Print to serial and LCD]
    K --> L[Serve web clients for 5 s]
    L --> M[Backlight off, Wi-Fi off]
    M --> N[Light sleep 10 s]
    N --> O[Wake: backlight on, Wi-Fi on,<br/>reconnect if needed]
    O --> H
```

Main parts of [`esp32_weather_station.ino`](firmware/esp32_weather_station/esp32_weather_station.ino):

| Function | Job |
|---|---|
| `setup()` | serial, I2C bus scan and LCD detection, LCD self-test, DHT start, Wi-Fi, web server |
| `connectWiFi()` | station mode, up to 30 connection attempts, prints the IP on serial and LCD |
| `loop()` | read and validate the sensor, update LCD, serve clients for `SERVER_TIMEOUT` (5 s), light sleep for `SLEEP_DURATION` (10 s), wake and reconnect |
| `serveWebClients()` | answers an HTTP request with an HTML page showing the latest reading, auto-refresh every 30 s |

## Setup

1. Install the [Arduino IDE](https://www.arduino.cc/en/software) and the **esp32 by Espressif Systems** board package (Boards Manager).
2. Install these libraries (Library Manager):
   * **DHT sensor library** by Adafruit (and its dependency **Adafruit Unified Sensor**)
   * **LiquidCrystal I2C** (the one providing `LiquidCrystal_I2C lcd(addr, 16, 2)` with `init()` / `backlight()`)
3. Wire the parts as in [docs/wiring.md](docs/wiring.md).
4. In `firmware/esp32_weather_station/`, copy `secrets.example.h` to `secrets.h` and enter your Wi-Fi name and password.
5. Open `esp32_weather_station.ino`, select your board (e.g. *ESP32 Dev Module*) and port, and upload.
6. Open the serial monitor at 115200 baud. Note the IP address it prints (also shown on the LCD).
7. Open `http://<that-ip>/` in a browser on the same network.

## Repository structure

```
esp32-weather-station/
├── firmware/
│   └── esp32_weather_station/
│       ├── esp32_weather_station.ino   # the firmware
│       └── secrets.example.h           # Wi-Fi credentials template (copy to secrets.h)
├── docs/
│   └── wiring.md                       # pin table and wiring sketch
├── LICENSE
└── README.md
```

The firmware is the original sketch from May 2025. The only change for publishing: the Wi-Fi name and password
moved out of the code into `secrets.h`, which git ignores.

## Design notes and known limitations

Things I would change in a next version, written down so the trade-offs are clear:

* **Web page only reachable 5 s per cycle.** Wi-Fi is switched off during the 10 s light sleep, so a browser
  request can time out if it arrives while the board sleeps. A fix: keep Wi-Fi in modem-sleep instead, or push
  readings to a server (e.g. over MQTT) instead of serving them.
* **"Last update" is the uptime.** The page prints `millis()/1000`, i.e. seconds since boot, not the age of the
  reading.
* **LCD reset uses a fixed address.** The reset write goes to `0x27` even when the scan found the display at
  `0x3F`.
* **Wi-Fi reconnect after sleep** restarts the radio with `esp_wifi_start()`; on some networks a full
  `WiFi.begin()` is more reliable.

## Next steps

* Publish readings over MQTT to a dashboard that keeps history (temperature and humidity over time).
* A wired **RS485** bus for measuring points the Wi-Fi does not reach: differential signalling over one twisted
  pair, several nodes, 120 Ω termination at both ends.
* Battery power with deep sleep for a longer runtime.

## Author

**Laith Bastoni** · B.Sc. Electrical Engineering ·
[laithbastoni.com](https://www.laithbastoni.com) · [LinkedIn](https://www.linkedin.com/in/laith-bastoni-76513824b)

[MIT License](LICENSE)

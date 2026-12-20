# ESP32 Wi-Fi weather station

**University project · German Jordanian University · May – Aug 2025**

[![Compile firmware](https://github.com/bastoni962/esp32-weather-station/actions/workflows/compile.yml/badge.svg)](https://github.com/bastoni962/esp32-weather-station/actions/workflows/compile.yml)

An ESP32 that measures **temperature and humidity** with a DHT22 sensor, shows them on a **16×2 I2C LCD**, and
serves a **live web dashboard** over Wi-Fi, so the room can be watched from any phone or laptop on the same
network.

Project page: **[laithbastoni.com/projects/esp32-sensor-network](https://www.laithbastoni.com/projects/esp32-sensor-network/)**

The repository holds two versions of the firmware, both original:

| Version | Folder | What it adds |
|---|---|---|
| **v2 (Aug 2025, current)** | [`firmware/esp32_weather_station`](firmware/esp32_weather_station/esp32_weather_station.ino) | always-on server, JSON endpoint `/data`, dashboard that updates itself every 5 s without reloading, red high-temperature warning above 28 °C, Serial Plotter output |
| v1 (May 2025) | [`firmware/esp32_weather_station_v1`](firmware/esp32_weather_station_v1/esp32_weather_station_v1.ino) | first version: static HTML page with 30 s page reload, light sleep between readings to save power |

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

**v2 (current)**

* Reads temperature (°C) and relative humidity (%) from a DHT22 on GPIO 4 every 5 seconds, without blocking the web server.
* Shows both values on a 16×2 LCD (`T:23.4°C` / `H:41.2%`); finds the LCD at I2C address `0x27` or `0x3F` by itself and keeps running without one.
* Runs an HTTP server on port 80 with two routes:
  * `GET /data` returns the latest reading as JSON, e.g. `{"temp":23.4,"hum":41.2}`.
  * any other path returns the dashboard page. Its JavaScript calls `/data` every 5 s and updates the numbers in place (AJAX, no page reload).
* Turns the page background red and shows **"Warning: High Temperature!"** above 28 °C.
* Ignores failed sensor reads (`NaN`) and keeps the last good values.
* Prints each reading to the serial monitor and in `Temperature:… Humidity:…` format for the Arduino **Serial Plotter**.

**v1 (May 2025)** served a static page that reloaded every 30 s, and put the ESP32 into 10 s light sleep between
readings (LCD backlight and Wi-Fi off) to save power.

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

v2 (current):

```mermaid
flowchart TD
    A[Power on] --> B[Serial 115200, I2C on GPIO 23/22 at 100 kHz]
    B --> C{I2C scan finds LCD<br/>at 0x27 or 0x3F?}
    C -- yes --> D[Init LCD, show 'LCD Ready']
    C -- no --> E[Run without display]
    D --> F[Start DHT22, connect Wi-Fi, up to 20 tries]
    E --> F
    F --> G[Show IP on serial + LCD, start web server]
    G --> H{5 s since last reading?}
    H -- yes --> I[Read DHT22; if valid: store, update LCD, serial, plotter]
    H -- no --> J
    I --> J{Client connected?}
    J -- "GET /data" --> K[Send JSON with latest values]
    J -- other path --> L[Send dashboard page]
    J -- none --> H
    K --> H
    L --> H
```

```
 Browser                         ESP32
   │  GET /                        │
   │ ─────────────────────────────►│  dashboard HTML + JavaScript
   │◄───────────────────────────── │
   │  every 5 s: GET /data         │
   │ ─────────────────────────────►│  {"temp":23.4,"hum":41.2}
   │◄───────────────────────────── │
   │  update numbers, red if > 28 °C
```

Main parts of [`esp32_weather_station.ino`](firmware/esp32_weather_station/esp32_weather_station.ino):

| Function | Job |
|---|---|
| `setup()` | serial, I2C scan and LCD detection, DHT start, Wi-Fi (20 tries), web server |
| `loop()` | non-blocking 5 s sensor timer (`millis()`), LCD + serial + plotter output, then `serveWebClients()` on every pass |
| `serveWebClients()` | routes `GET /data` to a JSON reply, everything else to the dashboard page with the AJAX script and the 28 °C alert |

## Setup

1. Install the [Arduino IDE](https://www.arduino.cc/en/software) and the **esp32 by Espressif Systems** board package (Boards Manager).
2. Install these libraries (Library Manager). The versions are the ones the project was built with:
   * **DHT sensor library** by Adafruit, 1.4.6
   * **Adafruit Unified Sensor**, 1.1.15 (dependency of the DHT library)
   * **LiquidCrystal I2C** by Frank de Brabander, 1.1.2
3. Wire the parts as in [docs/wiring.md](docs/wiring.md).
4. In the sketch folder, copy `secrets.example.h` to `secrets.h` and enter your Wi-Fi name and password.
5. Open `esp32_weather_station.ino` (or the v1 sketch), select your board (e.g. *ESP32 Dev Module*) and port, and upload.
6. Open the serial monitor at 115200 baud. Note the IP address it prints (also shown on the LCD).
7. Open `http://<that-ip>/` in a browser on the same network. The raw values are at `http://<that-ip>/data`.

**Build check:** both sketches compile for the ESP32 Dev Module (esp32 core 2.0.9, about 56 % of flash and 13 % of RAM).
Every push is compiled again by GitHub Actions (badge at the top).

## Repository structure

```
esp32-weather-station/
├── firmware/
│   ├── esp32_weather_station/            # v2, Aug 2025 (current): live AJAX dashboard + JSON endpoint
│   │   ├── esp32_weather_station.ino
│   │   └── secrets.example.h             # Wi-Fi credentials template (copy to secrets.h)
│   └── esp32_weather_station_v1/         # v1, May 2025: static page + light sleep
│       ├── esp32_weather_station_v1.ino
│       └── secrets.example.h
├── docs/
│   └── wiring.md                         # pin table and wiring sketch
├── LICENSE
└── README.md
```

Both sketches are the original code. The only change for publishing: the Wi-Fi name and password moved out of
the code into `secrets.h`, which git ignores, and two forward declarations were added at the top so the code
also compiles outside the Arduino IDE (e.g. PlatformIO). (Arduino needs each sketch in a folder with the same name, so v1
was renamed `esp32_weather_station_v1.ino`.)

## Design notes and known limitations

Written down so the trade-offs are clear:

* **v1 → v2:** v1 switched Wi-Fi off during its 10 s light sleep, so the page was only reachable about 5 s per
  cycle. v2 keeps the server always on and moves the sensor timing to a non-blocking `millis()` timer, so the
  dashboard is always reachable and updates live. The price is higher power use, fine for USB power.
* **No history yet.** The dashboard shows the latest value only; nothing is stored.
* **Before the first valid reading** the dashboard shows 0.0 °C / 0.0 %, the start values of the variables.
* **One client at a time.** The simple `WiFiServer` loop answers one request per pass, which is enough for a few viewers.

## Next steps

* Publish readings over MQTT and store them, so the dashboard can show temperature and humidity over time.
* A wired **RS485** bus for measuring points the Wi-Fi does not reach: differential signalling over one twisted
  pair, several nodes, 120 Ω termination at both ends.
* Battery power with deep sleep for a longer runtime.

## Author

**Laith Bastoni** · B.Sc. Electrical Engineering ·
[laithbastoni.com](https://www.laithbastoni.com) · [LinkedIn](https://www.linkedin.com/in/laith-bastoni-76513824b)

The firmware was written by hand by Laith Bastoni. Repository organised and documented with the help of Claude Code.

[MIT License](LICENSE)

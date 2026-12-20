# Wiring

All pin numbers come straight from the firmware (`esp32_weather_station.ino`).

| Part | Part pin | ESP32 DevKit pin | Note |
|---|---|---|---|
| DHT22 | VCC | 3V3 | |
| DHT22 | DATA | **GPIO 4** | `#define DHTPIN 4`; 10 kΩ pull-up from DATA to 3V3 (bare sensors need it, most breakout boards have it on board) |
| DHT22 | GND | GND | |
| 16×2 LCD with I2C backpack (PCF8574) | VCC | 5V (VIN) | most backpacks want 5 V for full contrast |
| LCD backpack | GND | GND | |
| LCD backpack | SDA | **GPIO 23** | `#define SDA_PIN 23` |
| LCD backpack | SCL | **GPIO 22** | `#define SCL_PIN 22` |
| ESP32 DevKit | USB | PC / 5 V USB supply | power + serial monitor at 115200 baud |

The LCD's I2C address is detected at start-up: the firmware scans the bus and accepts `0x27` or `0x3F`.

```
              ┌──────────────────────┐
   USB 5 V ──►│      ESP32 DevKit    │
              │                      │
     3V3 ─────┤3V3             GPIO23├───── SDA ─┐
     GND ─────┤GND             GPIO22├───── SCL ─┤  16×2 LCD
              │                   5V ├───── VCC ─┤  (I2C backpack)
              │                  GND ├───── GND ─┘
              │                      │
              │               GPIO 4 ├───── DATA ─┐
              │                  3V3 ├───── VCC ──┤  DHT22
              │                  GND ├───── GND ──┘
              └──────────────────────┘     (10 kΩ DATA → 3V3)
```

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <WiFi.h>

// ===== LCD Setup =====
LiquidCrystal_I2C lcd(0x27, 16, 2);
bool lcd_found = false;

// ===== DHT Setup =====
#define DHTPIN 4
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// Forward declarations (the Arduino IDE adds these automatically; PlatformIO and plain C++ need them)
void serveWebClients(float temperature, float humidity);

// ===== Wi-Fi Setup =====
// Credentials live in secrets.h (not committed). Copy secrets.example.h to secrets.h and fill it in.
#include "secrets.h"
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;
WiFiServer server(80);

// ===== I2C Pins =====
#define SDA_PIN 23
#define SCL_PIN 22

// ===== Global Sensor Data =====
float latestTemp = 0;
float latestHum = 0;

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("🌦 ESP32 Weather Station Starting...");

  // I2C Init
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(100000);

  // Scan I2C addresses
  for (byte address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      if (address == 0x27 || address == 0x3F) {
        lcd = LiquidCrystal_I2C(address, 16, 2);
        lcd_found = true;
        Serial.print("✅ LCD found at 0x");
        Serial.println(address, HEX);
        break;
      }
    }
  }

  if (lcd_found) {
    lcd.init();
    lcd.backlight();
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("LCD Ready");
  }

  // Init DHT sensor
  dht.begin();

  // Connect WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 20) {
    delay(500);
    Serial.print(".");
    tries++;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("✅ WiFi connected. IP: ");
    Serial.println(WiFi.localIP());

    if (lcd_found) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("WiFi OK");
      lcd.setCursor(0, 1);
      lcd.print(WiFi.localIP());
    }
  } else {
    Serial.println("❌ WiFi failed.");
    if (lcd_found) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("WiFi Failed");
    }
  }

  server.begin();
}

void loop() {
  static unsigned long lastReadTime = 0;
  unsigned long now = millis();

  // Read sensor every 5s
  if (now - lastReadTime >= 5000) {
    lastReadTime = now;

    float temp = dht.readTemperature();
    float hum = dht.readHumidity();

    if (!isnan(temp) && !isnan(hum)) {
      latestTemp = temp;
      latestHum = hum;

      // ===== LCD update =====
      if (lcd_found) {
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("T:");
        lcd.print(temp, 1);
        lcd.write(223); // degree symbol
        lcd.print("C");

        lcd.setCursor(0, 1);
        lcd.print("H:");
        lcd.print(hum, 1);
        lcd.print("%");
      }

      // ===== Serial Monitor =====
      Serial.print("🌡 ");
      Serial.print(temp, 1);
      Serial.print(" °C  |  💧 ");
      Serial.print(hum, 1);
      Serial.println(" %");

      // ===== Serial Plotter =====
      Serial.print("Temperature:");
      Serial.print(temp);
      Serial.print(" Humidity:");
      Serial.println(hum);
    } else {
      Serial.println("❌ DHT Sensor Error");
    }
  }

  serveWebClients(latestTemp, latestHum);
}

void serveWebClients(float temperature, float humidity) {
  WiFiClient client = server.available();
  if (!client) return;

  String request = client.readStringUntil('\r');
  client.flush();

  // ✅ JSON endpoint at /data
  if (request.indexOf("GET /data") != -1) {
    client.println("HTTP/1.1 200 OK");
    client.println("Content-Type: application/json");
    client.println("Connection: close");
    client.println();
    client.print("{\"temp\":");
    client.print(temperature, 1);
    client.print(",\"hum\":");
    client.print(humidity, 1);
    client.println("}");
    client.stop();
    return;
  }

  // ✅ HTML web page
  client.println("HTTP/1.1 200 OK");
  client.println("Content-Type: text/html");
  client.println("Connection: close");
  client.println();

  client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
  client.println("<title>ESP32 Weather Station</title>");
  client.println("<meta name='viewport' content='width=device-width, initial-scale=1'>");

  // CSS
  client.println("<style>");
  client.println("body{text-align:center;font-family:sans-serif; transition:background-color 1s ease;}");
  client.println(".reading{font-size:26px; margin:10px;}");
  client.println(".status{font-weight:bold;}");
  client.println("</style>");

  // JavaScript AJAX
  client.println("<script>");
  client.println("function updateData() {");
  client.println("  fetch('/data').then(res => res.json()).then(data => {");
  client.println("    document.getElementById('temp').innerText = data.temp.toFixed(1) + ' °C';");
  client.println("    document.getElementById('hum').innerText = data.hum.toFixed(1) + ' %';");

  client.println("    if (data.temp > 28) {");
  client.println("      document.body.style.backgroundColor = '#ffcccc';");
  client.println("      document.getElementById('alert').style.display = 'block';");
  client.println("    } else {");
  client.println("      document.body.style.backgroundColor = '#f0f0f0';");
  client.println("      document.getElementById('alert').style.display = 'none';");
  client.println("    }");
  client.println("  });");
  client.println("}");
  client.println("setInterval(updateData, 5000);");
  client.println("window.onload = updateData;");
  client.println("</script>");

  client.println("</head><body>");
  client.println("<h2>🌦 ESP32 Weather Station</h2>");
  client.println("<div class='reading'>Temperature: <span id='temp'>--</span></div>");
  client.println("<div class='reading'>Humidity: <span id='hum'>--</span></div>");
  client.println("<div id='alert' class='status' style='color:red; display:none;'>⚠️ Warning: High Temperature!</div>");
  client.println("</body></html>");

  client.stop();
}

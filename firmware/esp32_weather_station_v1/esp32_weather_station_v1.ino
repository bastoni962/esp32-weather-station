#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_sleep.h>

// ===== LCD Setup =====
// Try both addresses - many LCD displays use 0x27 instead of 0x3F
LiquidCrystal_I2C lcd(0x27, 16, 2);  // First try with 0x27 address

// ===== DHT Setup =====
#define DHTPIN 4         // GPIO where DHT22 is connected
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// Forward declarations (the Arduino IDE adds these automatically; PlatformIO and plain C++ need them)
void connectWiFi();
void serveWebClients(float temperature, float humidity);

// ===== Wi-Fi Setup =====
// Credentials live in secrets.h (not committed). Copy secrets.example.h to secrets.h and fill it in.
#include "secrets.h"
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;
WiFiServer server(80);

// ===== I2C Pins for ESP32 =====
#define SDA_PIN 23       // Using GPIO 23 for SDA as requested
#define SCL_PIN 22

// ===== Sleep Parameters =====
#define SLEEP_DURATION 10       // Sleep time in seconds between readings
#define SERVER_TIMEOUT 5000     // Time to wait for clients in milliseconds

bool lcd_found = false;  // Flag to track if LCD is detected
unsigned long serverStartTime = 0;

void setup() {
  // Start Serial
  Serial.begin(115200);
  delay(1000);  // Give the serial connection time to start up
  Serial.println("\n\nESP32 Weather Station Starting...");
  
  // Start I2C with custom pins
  Wire.begin(SDA_PIN, SCL_PIN);
  
  // Try a lower speed for I2C which can help with longer wires or interference
  Wire.setClock(100000); // Set to 100kHz standard speed
  
  // Scan I2C addresses to find the LCD
  Serial.println("Scanning I2C addresses...");
  byte error, address;
  int deviceCount = 0;
  
  for(address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    error = Wire.endTransmission();
    
    if(error == 0) {
      Serial.print("I2C device found at address 0x");
      if(address < 16) Serial.print("0");
      Serial.print(address, HEX);
      Serial.println();
      
      deviceCount++;
      
      if(address == 0x27 || address == 0x3F) {
        lcd_found = true;
        // Update the LCD address
        lcd = LiquidCrystal_I2C(address, 16, 2);
        Serial.print("LCD found at address 0x");
        Serial.println(address, HEX);
      }
    }
  }
  
  if(deviceCount == 0) {
    Serial.println("No I2C devices found - check your wiring!");
  } else {
    Serial.print("Found ");
    Serial.print(deviceCount);
    Serial.println(" device(s)");
  }

  // Initialize LCD if found
  if(lcd_found) {
    // Initialize LCD with explicit reset sequence
    Wire.beginTransmission(0x27);  // Use the address found by the scanner
    Wire.write(0x00);  // Send a reset command to the LCD controller
    Wire.endTransmission();
    delay(100);
    
    lcd.init();  // Use init() instead of begin()
    delay(100);  // Give LCD time to initialize
    
    // Test LCD backlight and display
    lcd.backlight();
    lcd.clear();
    
    // Print a test message to verify display is working
    lcd.setCursor(0, 0);
    lcd.print("LCD Test");
    lcd.setCursor(0, 1);
    lcd.print("Hello World!");
    
    // Debug message
    Serial.println("LCD initialized - test message displayed");
    
    // Wait 3 seconds to see if test message appears
    delay(3000);
    
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Connecting WiFi");
  } else {
    Serial.println("LCD not found! Running without display.");
  }

  // Start DHT
  dht.begin();
  Serial.println("DHT sensor initialized");

  // Connect Wi-Fi
  connectWiFi();

  server.begin();
  Serial.println("Web server started");
  serverStartTime = millis();
}

void connectWiFi() {
  Serial.print("Connecting to WiFi ");
  Serial.println(ssid);
  
  WiFi.mode(WIFI_STA); // Set WiFi to station mode explicitly
  WiFi.disconnect();   // Disconnect from any previous connections
  delay(100);
  
  WiFi.begin(ssid, password);
  int wifiAttempts = 0;
  while (WiFi.status() != WL_CONNECTED && wifiAttempts < 30) { // Increased timeout
    delay(1000);      // Longer delay between attempts
    Serial.print(".");
    wifiAttempts++;
  }

  // Check if connected
  if(WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
    
    if(lcd_found) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("WiFi Connected");
      lcd.setCursor(0, 1);
      lcd.print(WiFi.localIP());
    }
  } else {
    Serial.println("\nWiFi connection failed");
    if(lcd_found) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("WiFi Failed");
    }
  }
  delay(2000);
}

void loop() {
  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();

  // Check if sensor read failed
  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("Failed to read from DHT sensor");
    if(lcd_found) {
      lcd.setCursor(0, 1);
      lcd.print("Sensor Error     ");
    }
    delay(2000);
    return;
  }

  // Print to Serial
  Serial.print("Temp: ");
  Serial.print(temperature);
  Serial.print("°C, Humidity: ");
  Serial.print(humidity);
  Serial.println("%");

  // Print to LCD if available
  if(lcd_found) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("T:");
    lcd.print(temperature, 1);
    lcd.write(223); // degree symbol
    lcd.print("C");

    lcd.setCursor(0, 1);
    lcd.print("H:");
    lcd.print(humidity, 1);
    lcd.print("%");
  }

  // Handle web clients for a set period
  unsigned long startTime = millis();
  while (millis() - startTime < SERVER_TIMEOUT) {
    serveWebClients(temperature, humidity);
    delay(100);  // Short delay to prevent CPU hogging
  }

  // Prepare for sleep
  Serial.println("Preparing for light sleep...");
  
  // Turn off LCD backlight to save power
  if(lcd_found) {
    lcd.noBacklight();
  }

  // Put WiFi into sleep mode to save power
  Serial.println("Setting WiFi to sleep mode");
  esp_wifi_stop();
  
  // Configure light sleep
  Serial.printf("Entering light sleep for %d seconds\n", SLEEP_DURATION);
  esp_sleep_enable_timer_wakeup(SLEEP_DURATION * 1000000ULL);
  
  // Actually go to sleep
  esp_light_sleep_start();
  
  // Code resumes here after waking up
  Serial.println("Waking up from light sleep");
  
  // Turn LCD backlight back on
  if(lcd_found) {
    lcd.backlight();
  }
  
  // Reconnect WiFi after sleep
  WiFi.mode(WIFI_STA);
  esp_wifi_start();
  
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected after sleep, reconnecting...");
    connectWiFi();
  } else {
    Serial.println("WiFi connection maintained");
  }
}

void serveWebClients(float temperature, float humidity) {
  WiFiClient client = server.available();
  if (client) {
    Serial.println("New Client");
    String request = client.readStringUntil('\r');
    client.flush();

    client.println("HTTP/1.1 200 OK");
    client.println("Content-Type: text/html");
    client.println("Connection: close");  // Added to properly close connection
    client.println();
    
    // Create a more user-friendly web page
    client.println("<!DOCTYPE html><html>");
    client.println("<head>");
    client.println("<title>ESP32 Weather Station</title>");
    client.println("<meta name='viewport' content='width=device-width, initial-scale=1'>");
    client.println("<style>");
    client.println("body { font-family: Arial, sans-serif; margin: 20px; text-align: center; }");
    client.println(".container { max-width: 400px; margin: 0 auto; padding: 20px; border: 1px solid #ddd; border-radius: 10px; }");
    client.println(".reading { font-size: 24px; margin: 10px 0; }");
    client.println("</style>");
    client.println("</head>");
    
    client.println("<body>");
    client.println("<div class='container'>");
    client.println("<h2>ESP32 Weather Station</h2>");
    
    client.println("<div class='reading'>");
    client.print("Temperature: <strong>");
    client.print(temperature, 1);
    client.println(" &deg;C</strong></div>");
    
    client.println("<div class='reading'>");
    client.print("Humidity: <strong>");
    client.print(humidity, 1);
    client.println(" %</strong></div>");
    
    client.println("<p><small>Last update: " + String(millis() / 1000) + " seconds ago</small></p>");
    client.println("<p><small>Auto-refresh every 30 seconds</small></p>");
    client.println("<script>setTimeout(function(){ location.reload(); }, 30000);</script>");
    client.println("</div></body></html>");

    client.stop();
    Serial.println("Client disconnected");
  }
}
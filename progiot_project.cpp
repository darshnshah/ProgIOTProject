#include <Arduino.h>
#include <WiFi.h>
#include <WebSocketsClient.h>
#include <LiquidCrystal.h>
#include "DHT.h"

// --- PIN DEFINITIONS (MATCHES YOUR DIAGRAM) ---
const int RS = 13;   
const int E = 12;    
const int D4 = 14;   
const int D5 = 27;   
const int D6 = 26;   
const int D7 = 25;   
LiquidCrystal lcd(RS, E, D4, D5, D6, D7); // RW is tied to GND

const int PIR_PIN = 15;        
const int DHT_PIN = 4;         
const int GAS_SENSOR_PIN = 34;
const int LDR_PIN = 35;        
#define DHTTYPE DHT22
DHT dht(DHT_PIN, DHTTYPE);

// --- WIFI & WEBSOCKETS (FOR VS CODE) ---
const char* ssid = "Wokwi-GUEST";
const char* password = "";
const char* websocket_server = "127.0.0.1"; // The magic of the VS Code gateway
const uint16_t websocket_port = 1880;        // Default Node-RED port
const char* websocket_path = "/wokwi-serial";  // Must match your Node-RED node
WebSocketsClient webSocket;
bool webSocketConnected = false;

// --- SENSOR THRESHOLDS ---
const int GAS_THRESHOLD = 2000; 
const int DARK_THRESHOLD = 1500; 

// --- VARIABLES ---
int gasValue = 0;
int lightValue = 0;
float temperatureC = 0.0;
float humidity = 0.0;
int pirState = LOW;

// --- WEBSOCKET EVENT HANDLER ---
void webSocketEvent(WStype_t type, uint8_t * payload, size_t length) {
  // This function tells us when we are connected or disconnected
  switch(type) {
    case WStype_DISCONNECTED:
      webSocketConnected = false;
      break;
    case WStype_CONNECTED:
      webSocketConnected = true;
      break;
    default:
      break;
  }
}

// --- SETUP ---
void setup() {
  // We're not even going to TRY Serial.begin(). It's a jinx.
  
  dht.begin();
  
  lcd.begin(16, 2);
  lcd.print("Starting...");
  delay(1000);

  // 1. Connect to WiFi
  lcd.clear();
  lcd.print("Connecting WiFi");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    lcd.print(".");
  }

  // 2. Connect to WebSocket (Node-RED)
  lcd.clear();
  lcd.print("Connecting WS...");
  webSocket.begin(websocket_server, websocket_port, websocket_path);
  webSocket.onEvent(webSocketEvent);
  
  pinMode(PIR_PIN, INPUT);
  
  lcd.clear();
  lcd.print("System Ready.");
}

// --- MAIN LOOP ---
void loop() {
  // This line is MANDATORY. It keeps the WebSocket alive.
  webSocket.loop(); 
  
  pirState = digitalRead(PIR_PIN); 

  if (pirState == HIGH) {
    // Read all sensors
    temperatureC = dht.readTemperature();
    humidity = dht.readHumidity();
    gasValue = analogRead(GAS_SENSOR_PIN);
    lightValue = analogRead(LDR_PIN);

    // Handle bad sensor reads
    if (isnan(temperatureC) || isnan(humidity)) {
      temperatureC = 0.0; 
      humidity = 0.0;
    }

    // --- Update LCD Display ---
    lcd.setCursor(0, 0); 
    lcd.print("T:");
    lcd.print(temperatureC, 1);
    lcd.print((char)223);
    lcd.print("C H:");
    lcd.print(humidity, 0);
    lcd.print("% ");
    lcd.setCursor(0, 1);
    lcd.print("Gas:");
    if (gasValue > GAS_THRESHOLD) {
      lcd.print("DANGER! "); 
    } else {
      lcd.print(gasValue);
      lcd.print(" OK ");
    }
    
    // --- Construct JSON ---
    String json = "{";
    json += "\"motion\":true,";
    json += "\"temp\":"; json += temperatureC; json += ",";
    json += "\"humidity\":"; json += humidity; json += ",";
    json += "\"gas\":"; json += gasValue; json += ",";
    json += "\"light\":"; json += lightValue; json += ",";
    json += "\"gas_alert\":\"";
    json += (gasValue > GAS_THRESHOLD ? "DANGER" : "OK");
    json += "\",\"light_alert\":\"";
    json += (lightValue < DARK_THRESHOLD ? "DARK" : "BRIGHT");
    json += "\"}";

    // --- Send to Node-RED via WebSocket ---
    if (webSocketConnected) {
      webSocket.sendTXT(json);
    } else {
      // If we're not connected, try to reconnect.
      // The webSocket.loop() should handle this, but
      // we can also be more aggressive.
    }

  } else {
    // --- Update LCD for standby ---
    lcd.setCursor(0, 0);
    lcd.print("System Monitoring");
    lcd.setCursor(0, 1);
    if (webSocketConnected) {
      lcd.print("No Motion (WS OK)");
    } else {
      lcd.print("No Motion (WS NO)"); // This will tell us if WS is the problem
    }
  }

  delay(2000); // Check every 2 seconds
}
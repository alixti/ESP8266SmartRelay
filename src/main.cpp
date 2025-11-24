#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ESP8266WiFi.h>
#include <ESPAsyncWebServer.h>

#include "config.h"
#include "fauxmoESP.h"

// WiFi monitoring
unsigned long previousMillis = 0;
bool wasConnected = false;

// Relay state
bool relayState = false;

// Helper functions for relay control with inversion support
void setRelayOn() {
  relayState = true;
  digitalWrite(RELAY_PIN, RELAY_INVERTED ? LOW : HIGH);
}

void setRelayOff() {
  relayState = false;
  digitalWrite(RELAY_PIN, RELAY_INVERTED ? HIGH : LOW);
}

AsyncWebServer server(80);
fauxmoESP fauxmo;

// HTML page stored in flash memory
const char HTML_PAGE[] PROGMEM = R"(<!DOCTYPE HTML>
<html>
<head>
    <title>%TITLE%</title>
    <meta name='viewport' content='width=device-width, initial-scale=1'>
    <style>
        * { box-sizing: border-box; margin: 0; padding: 0; }
        body {
            font-family: 'Segoe UI', Arial, sans-serif;
            background: #1a1a1a;
            color: #fff;
            min-height: 100vh;
            display: flex;
            justify-content: center;
            align-items: center;
            padding: 15px;
        }
        .container {
            max-width: 400px;
            width: 100%;
        }
        h1 {
            font-size: 24px;
            margin-bottom: 20px;
            text-align: center;
            text-transform: uppercase;
            letter-spacing: 2px;
        }
        .status {
            background: #2d2d2d;
            padding: 20px;
            border-radius: 15px;
            margin-bottom: 20px;
            text-align: center;
            box-shadow: 0 4px 6px rgba(0,0,0,0.1);
        }
        .status-value {
            font-size: 20px;
            font-weight: bold;
            color: #4CAF50;
            margin-top: 8px;
        }
        .status-value.off {
            color: #f44336;
        }
        button {
            width: 100%;
            padding: 15px;
            font-size: 16px;
            margin: 10px 0;
            border: none;
            border-radius: 25px;
            cursor: pointer;
            transition: all 0.3s;
            text-transform: uppercase;
            letter-spacing: 1px;
            font-weight: 700;
            color: #fff;
        }
        button:hover:not(:disabled) {
            transform: translateY(-2px);
            box-shadow: 0 4px 8px rgba(0,0,0,0.3);
        }
        button:disabled {
            opacity: 0.6;
            cursor: not-allowed;
        }
        .btn-on {
            background: linear-gradient(45deg, #4CAF50, #45a049);
        }
        .btn-off {
            background: linear-gradient(45deg, #f44336, #e53935);
        }
        .btn-reset {
            background: linear-gradient(45deg, #FF9800, #F57C00);
        }
        .loading {
            display: none;
            text-align: center;
            margin-top: 10px;
            color: #888;
        }
        .loading.show {
            display: block;
        }
    </style>
</head>
<body>
    <div class='container'>
        <h1>%TITLE%</h1>
        <div class='status'>
            <div>Status:</div>
            <div class='status-value' id='status'>Loading...</div>
        </div>
        <button class='btn-off' onclick='toggleRelay(false)'>Turn Off</button>
        <button class='btn-on' onclick='toggleRelay(true)'>Turn On</button>
        <button class='btn-reset' onclick='resetDevice()'>Reset Device</button>
        <div class='loading' id='loading'>Processing...</div>
    </div>
    <script>
        async function updateStatus() {
            try {
                const response = await fetch('/status');
                if (!response.ok) throw new Error('Network response error');
                const data = await response.json();
                const statusEl = document.getElementById('status');
                statusEl.textContent = data.relay ? 'ON' : 'OFF';
                statusEl.className = 'status-value' + (data.relay ? '' : ' off');
            } catch (error) {
                console.error('Error fetching status:', error);
                document.getElementById('status').textContent = 'Error';
            }
        }

        async function toggleRelay(state) {
            const loading = document.getElementById('loading');
            const buttons = document.querySelectorAll('button');
            
            try {
                buttons.forEach(btn => btn.disabled = true);
                loading.classList.add('show');
                
                const endpoint = state ? '/on' : '/off';
                const response = await fetch(endpoint, { method: 'GET' });
                
                if (!response.ok) throw new Error('Failed to toggle relay');
                
                await new Promise(resolve => setTimeout(resolve, 500));
                await updateStatus();
            } catch (error) {
                console.error('Error toggling relay:', error);
                alert('Failed to control relay. Please try again.');
            } finally {
                loading.classList.remove('show');
                buttons.forEach(btn => btn.disabled = false);
            }
        }

        async function resetDevice() {
            if (!confirm('Are you sure you want to reset the device?')) return;
            
            const loading = document.getElementById('loading');
            const buttons = document.querySelectorAll('button');
            
            try {
                buttons.forEach(btn => btn.disabled = true);
                loading.classList.add('show');
                
                await fetch('/reset');
            } catch (error) {
                console.error('Error resetting device:', error);
            } finally {
                alert('Device is resetting. Please wait a moment and refresh the page.');
                location.reload();
            }
        }

        // Update status on page load and every 5 seconds
        updateStatus();
        setInterval(updateStatus, 5000);
    </script>
</body>
</html>)";

// API endpoint to get relay status
void handleGetStatus(AsyncWebServerRequest* request) {
  String response = "{\"relay\":";
  response += relayState ? "true" : "false";
  response += "}";
  request->send(200, "application/json", response);
}

// Serve main web page with modern fetch-based JavaScript
void handleRoot(AsyncWebServerRequest* request) {
  String title = String(DEVICE_HOSTNAME) + " Control";
  String html = FPSTR(HTML_PAGE);
  html.replace("%TITLE%", title);
  request->send(200, "text/html", html);
}

// Turn relay on
void handleOn(AsyncWebServerRequest* request) {
  setRelayOn();
  request->send(200, "text/plain", "OK");
}

// Turn relay off
void handleOff(AsyncWebServerRequest* request) {
  setRelayOff();
  request->send(200, "text/plain", "OK");
}

// Reset device
void handleReset(AsyncWebServerRequest* request) {
  request->send(200, "text/plain", "Resetting...");
  ESP.restart();
}

// Check WiFi connection and reconnect if necessary
void checkWiFiConnection() {
  if (WiFi.status() != WL_CONNECTED) {
    if (wasConnected) {
      wasConnected = false;
      WiFi.disconnect();
    }
    WiFi.hostname(DEVICE_HOSTNAME);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  } else if (!wasConnected) {
    wasConnected = true;
  }
}

void setup() {
  // Initialize relay pin
  pinMode(RELAY_PIN, OUTPUT);
  relayState = false;
  setRelayOff();

  // Connect to WiFi
  WiFi.mode(WIFI_STA);
  WiFi.hostname(DEVICE_HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }

  // Configure OTA updates
  ArduinoOTA.setHostname(DEVICE_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.setPort(OTA_PORT);

  ArduinoOTA.onStart([]() {
    setRelayOff();
  });

  ArduinoOTA.onEnd([]() {
    setRelayOff();
  });

  ArduinoOTA.begin();

  // Configure web server routes
  server.on("/", HTTP_GET, handleRoot);
  server.on("/on", HTTP_GET, handleOn);
  server.on("/off", HTTP_GET, handleOff);
  server.on("/reset", HTTP_GET, handleReset);
  server.on("/status", HTTP_GET, handleGetStatus);

  // Configure Fauxmo callbacks for gen1 and gen3 compatibility
  server.onRequestBody([](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
    if (fauxmo.process(request->client(), request->method() == HTTP_GET, request->url(), String((char*)data))) return;
  });

  server.onNotFound([](AsyncWebServerRequest* request) {
    String body = (request->hasParam("body", true)) ? request->getParam("body", true)->value() : String();
    if (fauxmo.process(request->client(), request->method() == HTTP_GET, request->url(), body)) return;
    request->send(404, "text/plain", "Not found");
  });

  server.begin();

  // Configure Fauxmo for Alexa integration
  fauxmo.createServer(false);  // Don't create internal server, use ours
  fauxmo.setPort(80);
  fauxmo.enable(true);
  fauxmo.addDevice(FAUXMO_DEVICE_NAME);

  fauxmo.onSetState([](unsigned char device_id, const char* device_name, bool state, unsigned char value) {
    if (state) {
      setRelayOn();
    } else {
      setRelayOff();
    }
  });
}

void loop() {
  unsigned long currentMillis = millis();

  // Check WiFi connection periodically
  if (currentMillis - previousMillis >= WIFI_CHECK_INTERVAL) {
    previousMillis = currentMillis;
    checkWiFiConnection();
  }

  // Handle OTA and Fauxmo requests when connected
  if (WiFi.status() == WL_CONNECTED) {
    ArduinoOTA.handle();
    fauxmo.handle();
  }
}
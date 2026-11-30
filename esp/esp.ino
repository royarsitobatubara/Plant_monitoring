#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <DHT.h>
#include <time.h>

#define DHT_PIN 4
#define DHT_TYPE DHT11
#define LED_SUCCESS 25
#define LED_ERROR 33
#define LED_FUNCTION 32
#define SOIL_PIN 34
#define RELAY_PIN 26
#define DRY_LIMIT 800
#define WET_LIMIT 500
#define API_SPREADSHEET "" // API APPSCRIPT

#define FLUSH_MORNING_HOUR 7
#define FLUSH_MORNING_MIN  0

#define FLUSH_EVENING_HOUR 16
#define FLUSH_EVENING_MIN  0

#define PUMP_DURATION 60000

#define DEFAULT_SSID "KOST MAMI 1"
#define DEFAULT_PASS "MAMI2025"

const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 7 * 3600;
const int   daylightOffset_sec = 0;

DHT dht(DHT_PIN, DHT_TYPE);
WebServer server(80);
DNSServer dnsServer;
Preferences preferences;

String currentSSID = "";
String currentPASS = "";

bool isPumpOn = false;
unsigned long pumpStartTime = 0;
int lastWateredHour = -1;
int lastWateredDay = -1;

unsigned long lastSendTime = 0;
const unsigned long sendInterval = 15000;

const int RELAY_ON = LOW;
const int RELAY_OFF = HIGH;

const char portalHTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="id">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Smart Plant WiFi Setup</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; font-family: 'Segoe UI', system-ui, sans-serif; }
    body {
      min-height: 100vh;
      display: flex;
      align-items: center;
      justify-content: center;
      background: linear-gradient(135deg, #0f172a 0%, #064e3b 100%);
      color: #f8fafc;
      padding: 20px;
    }
    .card {
      background: rgba(30, 41, 59, 0.85);
      backdrop-filter: blur(12px);
      border: 1px solid rgba(255, 255, 255, 0.1);
      border-radius: 20px;
      padding: 32px 28px;
      width: 100%;
      max-width: 400px;
      box-shadow: 0 25px 50px -12px rgba(0, 0, 0, 0.5);
    }
    .header { text-align: center; margin-bottom: 24px; }
    .icon {
      width: 56px; height: 56px;
      background: rgba(16, 185, 129, 0.15);
      color: #10b981;
      border-radius: 16px;
      display: inline-flex;
      align-items: center;
      justify-content: center;
      font-size: 28px;
      margin-bottom: 12px;
      border: 1px solid rgba(16, 185, 129, 0.3);
    }
    h1 { font-size: 22px; font-weight: 700; letter-spacing: -0.5px; }
    p { font-size: 13px; color: #94a3b8; margin-top: 6px; }
    .group { margin-bottom: 18px; }
    label { display: block; font-size: 13px; font-weight: 600; color: #cbd5e1; margin-bottom: 8px; }
    input {
      width: 100%;
      padding: 12px 14px;
      border-radius: 12px;
      border: 1px solid #334155;
      background: #0f172a;
      color: #f8fafc;
      font-size: 15px;
      outline: none;
      transition: all 0.2s;
    }
    input:focus { border-color: #10b981; box-shadow: 0 0 0 3px rgba(16, 185, 129, 0.2); }
    button {
      width: 100%;
      padding: 14px;
      border: none;
      border-radius: 12px;
      background: linear-gradient(135deg, #10b981 0%, #059669 100%);
      color: white;
      font-size: 15px;
      font-weight: 600;
      cursor: pointer;
      transition: transform 0.15s, box-shadow 0.15s;
      margin-top: 6px;
    }
    button:hover { transform: translateY(-1px); box-shadow: 0 10px 20px -5px rgba(16, 185, 129, 0.4); }
    button:active { transform: translateY(0); }
    .footer { text-align: center; margin-top: 20px; font-size: 12px; color: #64748b; }
  </style>
</head>
<body>
  <div class="card">
    <div class="header">
      <div class="icon">🌱</div>
      <h1>Konfigurasi WiFi</h1>
      <p>Jaringan sebelumnya tidak ditemukan. Masukkan kredensial WiFi baru untuk menyambungkan perangkat.</p>
    </div>
    <form action="/save" method="POST">
      <div class="group">
        <label for="ssid">Nama WiFi (SSID)</label>
        <input type="text" id="ssid" name="ssid" placeholder="Contoh: WiFi Rumah" required>
      </div>
      <div class="group">
        <label for="pass">Kata Sandi (Password)</label>
        <input type="password" id="pass" name="pass" placeholder="Masukkan password WiFi">
      </div>
      <button type="submit">Simpan & Hubungkan</button>
    </form>
    <div class="footer">ESP32 Smart Irrigation System</div>
  </div>
</body>
</html>
)rawliteral";

const char savedHTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="id">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Tersimpan</title>
  <style>
    body {
      min-height: 100vh; display: flex; align-items: center; justify-content: center;
      background: #0f172a; color: #f8fafc; font-family: 'Segoe UI', system-ui, sans-serif; text-align: center; padding: 20px;
    }
    .box { background: #1e293b; padding: 32px; border-radius: 20px; max-width: 360px; border: 1px solid rgba(16,185,129,0.3); }
    h2 { color: #10b981; margin-bottom: 10px; }
    p { color: #94a3b8; font-size: 14px; line-height: 1.5; }
  </style>
</head>
<body>
  <div class="box">
    <h2>✓ Konfigurasi Tersimpan</h2>
    <p>Perangkat sedang memulai ulang dan mencoba terhubung ke jaringan WiFi baru...</p>
  </div>
</body>
</html>
)rawliteral";

void setStatusLED(bool adaError) {
  if (adaError) {
    digitalWrite(LED_ERROR, HIGH);
    digitalWrite(LED_SUCCESS, LOW);
  } else {
    digitalWrite(LED_ERROR, LOW);
    digitalWrite(LED_SUCCESS, HIGH);
  }
}

void startConfigPortal() {
  setStatusLED(true);
  digitalWrite(LED_FUNCTION, LOW);
  digitalWrite(RELAY_PIN, RELAY_OFF);

  WiFi.disconnect(true);
  delay(200);
  WiFi.mode(WIFI_AP);
  WiFi.softAP("ESP32-Plant-Setup", "");

  dnsServer.start(53, "*", WiFi.softAPIP());

  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html", portalHTML);
  });

  server.on("/save", HTTP_POST, []() {
    String newSSID = server.arg("ssid");
    String newPASS = server.arg("pass");
    newSSID.trim();

    if (newSSID.length() > 0) {
      preferences.begin("wifi-cfg", false);
      preferences.putString("ssid", newSSID);
      preferences.putString("pass", newPASS);
      preferences.end();

      server.send_P(200, "text/html", savedHTML);
      delay(2000);
      ESP.restart();
    } else {
      server.send(400, "text/plain", "SSID tidak boleh kosong");
    }
  });

  server.onNotFound([]() {
    server.send_P(200, "text/html", portalHTML);
  });

  server.begin();
  Serial.println("Mode AP Aktif! Hubungkan ke WiFi: ESP32-Plant-Setup (IP: 192.168.4.1)");

  while (true) {
    dnsServer.processNextRequest();
    server.handleClient();
    delay(10);
  }
}

void connectToWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  setStatusLED(true);
  Serial.print("Mencari sinyal WiFi: ");
  Serial.println(currentSSID);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  WiFi.begin(currentSSID.c_str(), currentPASS.c_str());

  unsigned long startAttempt = millis();
  const unsigned long timeout = 15000;

  while (WiFi.status() != WL_CONNECTED) {
    setStatusLED(true);
    delay(500);
    Serial.print(".");
    if (millis() - startAttempt >= timeout) {
      Serial.println("\nWiFi tidak ditemukan! Membuka portal konfigurasi...");
      startConfigPortal();
    }
  }

  Serial.println("\nWiFi Terhubung!");
}

String getFormattedTime(int &currentHour, int &currentMinute, int &currentDay) {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    currentHour = -1;
    currentMinute = -1;
    currentDay = -1;
    return "1970-01-01 00:00:00";
  }
  currentHour = timeinfo.tm_hour;
  currentMinute = timeinfo.tm_min;
  currentDay = timeinfo.tm_mday;
  
  char timeStringBuff[25];
  strftime(timeStringBuff, sizeof(timeStringBuff), "%Y-%m-%d %H:%M:%S", &timeinfo);
  return String(timeStringBuff);
}

String urlEncode(String str) {
  String encodedString = "";
  char c, code0, code1;
  for (int i = 0; i < str.length(); i++) {
    c = str.charAt(i);
    if (c == ' ') {
      encodedString += "%20";
    } else if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      encodedString += c;
    } else {
      code1 = (c & 0xf) + '0';
      if ((c & 0xf) > 9) code1 = (c & 0xf) - 10 + 'A';
      c = (c >> 4) & 0xf;
      code0 = c + '0';
      if (c > 9) code0 = c - 10 + 'A';
      encodedString += '%';
      encodedString += code0;
      encodedString += code1;
    }
  }
  return encodedString;
}

void sendDataToSpreadsheet(String timestamp, float hum, float temp, int soil, bool pumpState) {
  if (WiFi.status() != WL_CONNECTED) {
    connectToWiFi();
  }

  digitalWrite(LED_FUNCTION, HIGH);

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  String pumpStatusStr = pumpState ? "ON" : "OFF";

  String url = String(API_SPREADSHEET) +
               "?timestemp=" + urlEncode(timestamp) +
               "&hum=" + String(hum, 1) +
               "&temp=" + String(temp, 1) +
               "&soil=" + String(soil) +
               "&pump=" + pumpStatusStr;

  Serial.println("Mengirim data ke Spreadsheet...");
  http.begin(client, url);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

  int httpResponseCode = http.GET();
  if (httpResponseCode > 0) {
    Serial.print("HTTP Response code: ");
    Serial.println(httpResponseCode);
  } else {
    Serial.print("Gagal kirim data, kode error: ");
    Serial.println(httpResponseCode);
  }
  http.end();

  if (!isPumpOn) {
    digitalWrite(LED_FUNCTION, LOW);
  }
}

void setup() {
  Serial.begin(9600);
  analogReadResolution(10);

  pinMode(LED_SUCCESS, OUTPUT);
  pinMode(LED_ERROR, OUTPUT);
  pinMode(LED_FUNCTION, OUTPUT);
  pinMode(RELAY_PIN, OUTPUT);

  setStatusLED(true);
  digitalWrite(LED_FUNCTION, LOW);
  digitalWrite(RELAY_PIN, RELAY_OFF);
  delay(1500);

  preferences.begin("wifi-cfg", true);
  currentSSID = preferences.getString("ssid", DEFAULT_SSID);
  currentPASS = preferences.getString("pass", DEFAULT_PASS);
  preferences.end();

  dht.begin();

  connectToWiFi();

  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  Serial.println("Menunggu sinkronisasi waktu WIB...");
  struct tm timeinfo;
  while (!getLocalTime(&timeinfo)) {
    setStatusLED(true);
    delay(500);
    Serial.print("*");
  }
  Serial.println("\nWaktu WIB berhasil disinkronkan!");
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("STATUS: WiFi Terputus!");
    connectToWiFi();
  }

  int currentHour = -1;
  int currentMinute = -1;
  int currentDay = -1;
  String timestamp = getFormattedTime(currentHour, currentMinute, currentDay);

  float hum = dht.readHumidity();
  float temp = dht.readTemperature();
  int soil = analogRead(SOIL_PIN);

  bool dhtError = (isnan(hum) || isnan(temp));

  if (dhtError) {
    setStatusLED(true);
    Serial.println("STATUS ERROR: Sensor DHT11 tidak terdeteksi!");
    hum = 0.0;
    temp = 0.0;
  } else {
    setStatusLED(false);
  }

  bool isMorningTime = (currentHour == FLUSH_MORNING_HOUR && currentMinute == FLUSH_MORNING_MIN);
  bool isEveningTime = (currentHour == FLUSH_EVENING_HOUR && currentMinute == FLUSH_EVENING_MIN);
  bool isScheduledTime = (isMorningTime || isEveningTime);
  bool notWateredYet = !(lastWateredDay == currentDay && lastWateredHour == currentHour);

  if (isScheduledTime && notWateredYet && !isPumpOn && !dhtError) {
    if (soil >= DRY_LIMIT) {
      isPumpOn = true;
      pumpStartTime = millis();
      lastWateredDay = currentDay;
      lastWateredHour = currentHour;
      digitalWrite(RELAY_PIN, RELAY_ON);
      Serial.println("Jadwal penyiraman tiba & tanah kering! Pompa MENYALA selama 1 menit.");
    } 
    // else {
    //   lastWateredDay = currentDay;
    //   lastWateredHour = currentHour;
    //   Serial.println("Jadwal penyiraman tiba, tetapi tanah sudah lembap. Pompa tetap MATI.");
    // }
  }

  if (isPumpOn) {
    if (millis() - pumpStartTime >= PUMP_DURATION || soil <= WET_LIMIT || dhtError) {
      isPumpOn = false;
      digitalWrite(RELAY_PIN, RELAY_OFF);
      Serial.println("Durasi 1 menit selesai / tanah sudah basah. Pompa MATI.");
    }
  }

  digitalWrite(LED_FUNCTION, isPumpOn ? HIGH : LOW);

  Serial.printf("[%s] Temp: %.1f°C | Hum: %.1f%% | Soil: %d | Pump: %s\n",
                timestamp.c_str(), temp, hum, soil, isPumpOn ? "ON" : "OFF");

  if (millis() - lastSendTime >= sendInterval) {
    lastSendTime = millis();
    sendDataToSpreadsheet(timestamp, hum, temp, soil, isPumpOn);
  }

  delay(1000);
}
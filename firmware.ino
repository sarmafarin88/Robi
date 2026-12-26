// ============================================================
// IRON ROBI — Minimal Test Firmware v0.1.0
// ESP32-S3 N16R8 | Arduino Core 3.x
// For GitHub Actions build test
// ============================================================

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <U8g2lib.h>
#include <LittleFS.h>
#include <SPI.h>
#include <esp_task_wdt.h>
#include <math.h>

// ============================================================
// SECRETS
// ============================================================

#define WIFI_SSID     "WiFi-Robot"
#define WIFI_PASS     "12345678"
#define WEB_USER      "robi"
#define WEB_PASS      "VoTeVW-97UBaURLt_xrkhuBK"

// ============================================================
// GPIO
// ============================================================

#define OLED_SCK     9
#define OLED_MOSI    8
#define OLED_RST     4
#define OLED_DC      5
#define OLED_CS      6

// ============================================================
// OBJECTS
// ============================================================

U8G2_SSD1309_128X64_NONAME0_F_4W_SW_SPI oled(
  U8G2_R0, OLED_SCK, OLED_MOSI, OLED_CS, OLED_DC, OLED_RST
);
WebServer server(80);

// ============================================================
// STATE
// ============================================================

int eyeX = 64, eyeY = 24, pupilX = 0, pupilY = 0;
bool isBlinking = false;
int currentFaceMood = 0;  // 0=neutral, 1=happy, 2=angry, 3=sad
unsigned long lastEyeMove = 0, lastBlink = 0, lastFaceUpdate = 0;

// ============================================================
// FACE DRAWING
// ============================================================

void drawEye(int x, int y, bool closed, bool angry) {
  if (closed) {
    oled.drawLine(x - 10, y, x + 10, y);
    oled.drawLine(x - 10, y + 1, x + 10, y + 1);
    return;
  }
  oled.drawRBox(x - 12, y - 13, 25, 27, 9);
  oled.setDrawColor(0);
  oled.drawDisc(x, y, 6);
  oled.setDrawColor(1);
  oled.drawDisc(x - 2, y - 2, 2);
  if (angry) {
    oled.drawLine(x - 11, y - 16, x + 11, y - 12);
  }
}

void drawFace() {
  oled.clearBuffer();
  oled.setDrawColor(1);

  int cx = eyeX + pupilX;
  int cy = eyeY + pupilY;
  int dy = pupilY;

  drawEye(cx - 20, cy, isBlinking, currentFaceMood == 2);
  drawEye(cx + 20, cy, isBlinking, currentFaceMood == 2);

  if (currentFaceMood == 1) {
    // happy mouth
    oled.drawLine(cx - 12, 45 + dy, cx - 7, 50 + dy);
    oled.drawLine(cx - 7, 50 + dy, cx + 7, 50 + dy);
    oled.drawLine(cx + 7, 50 + dy, cx + 12, 45 + dy);
  } else if (currentFaceMood == 2) {
    // angry mouth
    oled.drawLine(cx - 10, 53 + dy, cx - 5, 48 + dy);
    oled.drawLine(cx - 5, 48 + dy, cx + 5, 48 + dy);
    oled.drawLine(cx + 5, 48 + dy, cx + 10, 53 + dy);
  } else if (currentFaceMood == 3) {
    // sad mouth
    oled.drawLine(cx - 9, 50 + dy, cx + 9, 50 + dy);
  } else {
    // neutral mouth
    oled.drawBox(cx - 6, 49 + dy, 13, 2);
  }

  oled.sendBuffer();
}

void updateFace() {
  unsigned long now = millis();
  static unsigned long nextBlink = 0, lastFrame = 0;
  static int targetX = 0, targetY = 0;

  if (!nextBlink) nextBlink = now + 3500;
  if (!isBlinking && (long)(now - nextBlink) >= 0) {
    isBlinking = true;
    lastBlink = now;
  } else if (isBlinking && now - lastBlink >= 120) {
    isBlinking = false;
    nextBlink = now + random(3000, 5000);
  }

  if (now - lastEyeMove >= 2000) {
    lastEyeMove = now;
    targetX = random(-14, 15);
    targetY = random(-5, 6);
  }

  if (now - lastFrame < 40) return;
  lastFrame = now;

  if (pupilX < targetX) pupilX++;
  else if (pupilX > targetX) pupilX--;
  if (pupilY < targetY) pupilY++;
  else if (pupilY > targetY) pupilY--;

  drawFace();
}

// ============================================================
// WEB DASHBOARD
// ============================================================

const char PAGE[] PROGMEM = R"HTML(
<!DOCTYPE html><html lang="fa" dir="rtl"><head>
<meta charset="UTF-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>IRON ROBI Test</title>
<style>
body{background:#0a0f1c;color:#e8f0ff;font-family:Tahoma;padding:20px;max-width:800px;margin:auto}
h1{color:#4fd1c5;border-bottom:2px solid #4fd1c5;padding-bottom:10px}
.card{background:#111827;border-radius:12px;padding:16px;margin:12px 0;border:1px solid #1f2937}
pre{background:#0a0f1c;padding:12px;border-radius:8px;white-space:pre-wrap;border:1px solid #1f2937}
button{background:#0e7490;color:white;cursor:pointer;border:none;padding:10px 20px;
border-radius:8px;margin:4px;font-family:Tahoma;font-weight:bold}
button:hover{background:#0891b2}
</style></head><body>
<h1>🤖 IRON ROBI Test</h1>
<div class="card"><h3>📊 وضعیت</h3><pre id="status">loading...</pre></div>
<div class="card"><h3>🎭 چهره</h3>
<button onclick="face(0)">😐 عادی</button>
<button onclick="face(1)">😊 خوشحال</button>
<button onclick="face(2)">😠 عصبانی</button>
<button onclick="face(3)">😢 ناراحت</button>
</div>
<script>
async function loadStatus(){
  try{
    let r = await fetch('/api/status');
    let d = await r.json();
    document.getElementById('status').textContent =
      'نسخه: ' + d.version +
      '\nWiFi: ' + (d.wifi ? '✅' : '❌') +
      '\nIP: ' + d.ip +
      '\nHeap: ' + d.heap +
      '\nUptime: ' + Math.floor(d.uptime / 1000) + 's' +
      '\nچهره: ' + d.face;
  }catch(e){
    document.getElementById('status').textContent = 'Error: ' + e;
  }
}
async function face(n){
  await fetch('/api/face?mood=' + n, {method:'POST'});
  loadStatus();
}
setInterval(loadStatus, 3000);
loadStatus();
</script></body></html>
)HTML";

bool authenticate() {
  return server.authenticate(WEB_USER, WEB_PASS);
}

void handleRoot() {
  if (!authenticate()) return;
  server.send_P(200, "text/html; charset=utf-8", PAGE);
}

void handleStatus() {
  if (!authenticate()) return;
  String json = "{";
  json += "\"version\":\"0.1.0\",";
  json += "\"wifi\":" + String(WiFi.isConnected() ? "true" : "false") + ",";
  json += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
  json += "\"heap\":" + String(ESP.getFreeHeap()) + ",";
  json += "\"uptime\":" + String(millis()) + ",";
  json += "\"face\":" + String(currentFaceMood);
  json += "}";
  server.send(200, "application/json; charset=utf-8", json);
}

void handleFace() {
  if (!authenticate()) return;
  if (!server.hasArg("mood")) {
    server.send(400, "text/plain", "missing mood");
    return;
  }
  int m = server.arg("mood").toInt();
  if (m < 0 || m > 3) m = 0;
  currentFaceMood = m;
  server.send(200, "application/json", "{\"ok\":true}");
}

// ============================================================
// SETUP
// ============================================================

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("╔══════════════════════════════╗");
  Serial.println("║   IRON ROBI Test v0.1.0      ║");
  Serial.println("╚══════════════════════════════╝");

  // LittleFS
  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS failed");
  } else {
    Serial.println("LittleFS ready");
  }

  // OLED
  oled.begin();
  oled.setFont(u8g2_font_6x12_tf);
  oled.clearBuffer();
  oled.drawUTF8(5, 25, "IRON ROBI");
  oled.drawUTF8(5, 45, "Test v0.1.0");
  oled.sendBuffer();
  Serial.println("OLED ready");

  // WiFi
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("WiFi connecting");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 25000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("WiFi: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi failed");
  }

  // Web server
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/face", HTTP_POST, handleFace);
  server.onNotFound([]() { server.send(404, "text/plain", "not found"); });
  server.begin();
  Serial.println("Web server started");

  // Watchdog
  esp_task_wdt_config_t wdt = {};
  wdt.timeout_ms = 60000;
  wdt.idle_core_mask = 0;
  wdt.trigger_panic = true;
  esp_task_wdt_reconfigure(&wdt);
  esp_task_wdt_add(NULL);

  Serial.println("READY");
}

// ============================================================
// LOOP
// ============================================================

void loop() {
  esp_task_wdt_reset();
  server.handleClient();
  updateFace();
  delay(2);
}

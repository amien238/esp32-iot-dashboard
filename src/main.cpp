#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <ThingSpeak.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "DHT.h"

#define DHTPIN 4
#define DHTTYPE DHT22
#define LDR_PIN 34   // LDR (NODE) -> GPIO34 (ADC)
#define SOIL_PIN 35

const char* NODE_RED_HOST = "http://192.168.31.194:1880";   // <--- ĐỔI IP NÀY
const char* NODE_RED_PATH = "/sensor";      // endpoint Node-RED


DHT dht(DHTPIN, DHTTYPE);

float hum = 0, temp = 0, hic = 0;
float lightPct = 0;

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire);

char ssid[] = "Wokwi-GUEST";
char pass[] = "";
WiFiClient client;

unsigned long myChannelNumber = 3064394;
const char * myWriteAPIKey = "Q0C1U02B034TQZ1I";

unsigned long previousMillis = 0;
const long ts_update_interval = 15000; // 15s

// --------- cấu hình ổn định cho LDR ---------
// Biên đo thực tế (hãy chỉnh theo 2 điểm tối/sáng bạn đo được)
const int LDR_MIN_RAW = 0;   // raw khi tối nhất
const int LDR_MAX_RAW = 3500;   // raw khi sáng nhất
// Lọc & khử rung
const float EMA_ALPHA = 0.15f;   // 0.05..0.3: càng nhỏ càng mượt
const int   MEDIAN_SAMPLES = 7;  // 5 hoặc 7
const int   RAW_DEADBAND   = 4;  // bỏ qua dao động nhỏ ±n counts
// Đảo chiều nếu cần (tối % thấp, sáng % cao). Nếu thấy ngược, set true.
const bool  INVERT_LIGHT   = true;

// Biên đo (tùy chọn): bên trái = ướt, bên phải = khô
const int   SOIL_WET_RAW  = 0;        // khi vặn về phía “ướt”
const int   SOIL_DRY_RAW  = 4095;     // khi vặn về phía “khô”
const float SOIL_EMA_ALPHA = 0.15f;   // mượt: nhỏ hơn, nhanh: lớn hơn
const int   SOIL_MEDIAN_N  = 7;       // 5 hoặc 7
const int   SOIL_DEADBAND  = 6;       // bỏ qua dao động nhỏ
const bool  SOIL_INVERT   = false;    // nếu chiều ngược ý → true
float soilPct = 0; // giá trị % ẩm đất để dùng chung (OLED + ThingSpeak)


// ------------------ Bitmap Icons -------------------
// 16x16 - Nhiệt độ (nhiệt kế)
const unsigned char PROGMEM icon_temp16[] = {
  0x06,0x00, 0x06,0x00, 0x06,0x00, 0x06,0x00,
  0x06,0x00, 0x06,0x00, 0x06,0x00, 0x06,0x00,
  0x0F,0x00, 0x1F,0x80, 0x3F,0xC0, 0x3F,0xC0,
  0x3F,0xC0, 0x1F,0x80, 0x0F,0x00, 0x06,0x00
};

// 16x16 - Độ ẩm (giọt nước)
const unsigned char PROGMEM icon_humid16[] = {
  0x03,0x00, 0x07,0x80, 0x0F,0xC0, 0x1F,0xE0,
  0x1F,0xE0, 0x3F,0xF0, 0x3F,0xF0, 0x3F,0xF0,
  0x1F,0xE0, 0x1F,0xE0, 0x0F,0xC0, 0x07,0x80,
  0x03,0x00, 0x03,0x00, 0x01,0x00, 0x00,0x00
};

// 16x16 - Ánh sáng (mặt trời + tia)
const unsigned char PROGMEM icon_light16[] = {
  0x01,0x00, 0x03,0x80, 0x07,0xC0, 0x0C,0x60,
  0x10,0x10, 0x10,0x10, 0x20,0x08, 0x21,0x08,
  0x20,0x08, 0x10,0x10, 0x10,0x10, 0x0C,0x60,
  0x07,0xC0, 0x03,0x80, 0x01,0x00, 0x00,0x00
};

// 16x16 - Độ ẩm đất (mầm cây + nền đất)
const unsigned char PROGMEM icon_soil16[] = {
  0x00,0x00, 0x01,0x00, 0x03,0x80, 0x06,0xC0,
  0x03,0x80, 0x01,0x00, 0x00,0x00, 0xFF,0xFF,
  0xFF,0xFF, 0xFF,0xFF, 0x00,0x00, 0x00,0x00,
  0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00
};


const unsigned char wifi_icon [] PROGMEM = {
  0x00,0x00,0x00,0x07,0xe0,0x1f,0xf8,0x7f,0xfc,0xff,0xfe,0x7f,0xfc,0x1f,0xf8,0x07,
  0xe0,0x00,0x00,0x00
};

const unsigned char wifi_dc [] PROGMEM = {
  0x00,0x00,0x00,0x03,0xc0,0x0f,0xf0,0x3f,0xf8,0x7f,0xfc,0x3f,0xf8,0x0f,0xf0,0x03,
  0xc0,0x00,0x00,0x00
};

const unsigned char Update_OK [] PROGMEM = {
  0x01,0x80,0x06,0xf0,0x10,0x18,0x20,0x20,0x40,0x40,0x32,0x0c,0x62,0x06,0x84,0x03,
  0x83,0x03,0x41,0x82,0x40,0x82,0x20,0x84,0x10,0x88,0x08,0x90,0x07,0xe0,0x01,0x80
};

const unsigned char Update_NOK [] PROGMEM = {
  0x01,0x80,0x06,0x70,0x08,0x08,0x10,0x10,0x20,0x20,0x44,0x44,0x82,0x82,0x82,0x82,
  0x82,0x82,0x44,0x44,0x20,0x20,0x10,0x10,0x08,0x08,0x06,0x70,0x01,0x80,0x00,0x00
};

// ---------- tiện ích ----------
template<int N> int medianRead(int pin) {
  int a[N];
  for (int i=0;i<N;i++){ a[i]=analogRead(pin); delay(1); }
  // sort nhỏ gọn
  for (int i=0;i<N-1;i++) for (int j=i+1;j<N;j++) if (a[j]<a[i]) { int t=a[i]; a[i]=a[j]; a[j]=t; }
  return a[N/2];
}
static inline float mapFloat(float x,float in_min,float in_max,float out_min,float out_max){
  return (x-in_min)*(out_max-out_min)/(in_max-in_min)+out_min;
}

void ConnectWIFI();

void sendToNodeRED(float t, float h, float l, float s) {
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http;
  String url = String(NODE_RED_HOST) + String(NODE_RED_PATH);
  http.begin(url);
  http.addHeader("Content-Type", "application/json");

  // tạo JSON gọn
  String body = "{\"temp\":" + String(t,1) +
                ",\"hum\":"   + String(h,0) +
                ",\"light\":" + String(l,0) +
                ",\"soil\":"  + String(s,0) + "}";

    int code = http.POST(body);
  Serial.printf("POST %s -> %d\n", url.c_str(), code);
  if (code <= 0) Serial.printf("HTTP err: %s\n", http.errorToString(code).c_str());
  http.end();
}



void setup() {
  Serial.begin(9600);
  dht.begin();

  // ADC
  analogReadResolution(12);                        // 0..4095
  analogSetPinAttenuation(LDR_PIN, ADC_11db);     // ~0..3.3V
  analogSetPinAttenuation(SOIL_PIN, ADC_11db); // đo ~0..3.3V


  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("SSD1306 allocation failed"));
    for(;;);
  }

  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(18, 20); display.println(F("Hellooo"));
  display.setCursor(10, 35); display.println(F("DHT22 + LDR + Soil Moisture"));
  display.display();
  delay(1200);

  WiFi.mode(WIFI_STA);
  ThingSpeak.begin(client);
  ConnectWIFI();
}

void loop() {
  // --- LDR: median + EMA + deadband ---
  static float emaRaw = -1;
  static int   lastStableRaw = -1;

  int med = medianRead<MEDIAN_SAMPLES>(LDR_PIN);    // lọc trung vị
  if (emaRaw < 0) emaRaw = med;
  emaRaw = EMA_ALPHA * med + (1.0f - EMA_ALPHA) * emaRaw;

  int stableRaw = lroundf(emaRaw);
  if (lastStableRaw >= 0 && abs(stableRaw - lastStableRaw) <= RAW_DEADBAND) {
    stableRaw = lastStableRaw; // giữ nguyên nếu biến động nhỏ
  } else {
    lastStableRaw = stableRaw;
  }

  // Quy đổi % theo biên cố định => độ sáng
  float pct = mapFloat(stableRaw, LDR_MIN_RAW, LDR_MAX_RAW, 0.0f, 100.0f);
  pct = constrain(pct, 0.0f, 100.0f);
  if (INVERT_LIGHT) pct = 100.0f - pct;
  lightPct = pct;

  Serial.print("raw="); Serial.print(stableRaw);
  Serial.print("  -> light%="); Serial.println(lightPct, 1);

  // --- DHT22 ---
  hum  = dht.readHumidity();
  temp = dht.readTemperature();
  if (isnan(hum) || isnan(temp)) {
    Serial.println(F("Loi doc DHT!")); delay(400); return;
  }
  hic = dht.computeHeatIndex(temp, hum, false);

  // ---- Soil from potentiometer ----
  int soilMed = medianRead<SOIL_MEDIAN_N>(SOIL_PIN);
  static float soilEma = soilMed;
  soilEma = SOIL_EMA_ALPHA*soilMed + (1.0f-SOIL_EMA_ALPHA)*soilEma;

  int soilRaw = lroundf(soilEma);
  static int soilLast = soilRaw;
  if (abs(soilRaw - soilLast) <= SOIL_DEADBAND) soilRaw = soilLast; else soilLast = soilRaw;

  // map ra % ẩm: 100% = ướt, 0% = khô (đổi SOIL_INVERT nếu cần)
  soilPct = (float)(soilRaw - SOIL_WET_RAW) * 100.0f / (float)(SOIL_DRY_RAW - SOIL_WET_RAW);
  soilPct = constrain(soilPct, 0.0f, 100.0f);
  if (SOIL_INVERT) soilPct = 100.0f - soilPct;

  // Debug
  Serial.print("Soil raw="); Serial.print(soilRaw);
  Serial.print("  Soil %="); Serial.println(soilPct, 1);



// --- OLED (icon 16x16) ---
display.clearDisplay();
display.setTextSize(1);

// Temp
display.drawBitmap(0, 0,  icon_temp16,  16, 16, WHITE); display.setCursor(20, 4); display.print("Temp: "); display.print(temp, 1); display.print(" C");

// Humidity
display.drawBitmap(0, 16, icon_humid16, 16, 16, WHITE); display.setCursor(20, 20); display.print("H: "); display.print(hum, 0); display.print(" %");

// Light
display.drawBitmap(0, 32, icon_light16, 16, 16, WHITE); display.setCursor(20, 36); display.print("Light: "); display.print((int)roundf(lightPct)); display.print(" %");

// Soil moisture
display.drawBitmap(0, 48, icon_soil16, 16, 16, WHITE); display.setCursor(20, 52); display.print("Soil: "); display.print((int)roundf(soilPct)); display.print(" %");

// WiFi status icon
if (WiFi.status() != WL_CONNECTED) {
  display.drawBitmap(110, 0, wifi_dc, 16, 16, WHITE);
} else {
  display.drawBitmap(110, 0, wifi_icon, 16, 16, WHITE);
}

  // --- ThingSpeak: 20s/lần ---
  unsigned long now = millis();
  if (now - previousMillis >= ts_update_interval) {
    previousMillis = now;

    if (WiFi.status() != WL_CONNECTED) {
      Serial.print("Reconnecting WiFi: "); Serial.println(ssid);
      WiFi.begin(ssid, pass);
      int i=0; while (WiFi.status()!=WL_CONNECTED && i<20){ delay(500); Serial.print("."); i++; }
      Serial.println(WiFi.status()==WL_CONNECTED ? " OK" : " FAIL");
    }

    ThingSpeak.setField(1, hum);
    ThingSpeak.setField(2, temp);
    ThingSpeak.setField(3, hic);
    ThingSpeak.setField(4, lightPct); // Light %
    ThingSpeak.setField(5, soilPct);   // Soil Moisture %

    // Gửi sang Node-RED (localhost)
    sendToNodeRED(temp, hum, lightPct, soilPct);


    int x = ThingSpeak.writeFields(myChannelNumber, myWriteAPIKey);
    Serial.println(x==200 ? "ThingSpeak OK" : String("ThingSpeak ERR ")+x);
    display.drawBitmap(90, 0, (x==200?Update_OK:Update_NOK), 16, 16, WHITE);
  }

  display.display();
  delay(250);
}

// -- giữ nguyên hàm ConnectWIFI của bạn --
void ConnectWIFI() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.print("Attempting to connect to SSID: ");
    Serial.println(ssid);

    WiFi.begin(ssid, pass);
    int i = 0, a = 0;

    while (WiFi.status() != WL_CONNECTED) {
      Serial.print(".");
      display.clearDisplay();
      display.setTextSize(1);
      if (a == 0) { display.drawBitmap(52, 15, wifi_icon, 16, 16, WHITE); a = 1; }
      else        { display.drawBitmap(52, 15, wifi_icon, 16, 16, BLACK); a = 0; }
      display.setCursor(25, 38); display.print("Connecting ...");
      display.display();
      delay(1000);
      if (++i >= 30) { Serial.println("\n Failed to Connect."); break; }
    }

    display.clearDisplay();
    display.setTextSize(1);
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("\n Connected!");
      display.drawBitmap(52, 15, wifi_icon, 16, 16, WHITE);
      display.setCursor(33, 38); display.print("Connected!");
    } else {
      display.drawBitmap(52, 15, wifi_dc, 16, 16, WHITE);
      display.setCursor(20, 38); display.print("Wifi Connection");
      display.setCursor(36, 48); display.print("Failed!");
    }
    display.display();
    delay(1200);
  }
}

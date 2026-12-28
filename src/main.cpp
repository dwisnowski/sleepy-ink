#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <qrcode.h>
#include "board_display.h"
#include "Fonts/FreeSans9pt7b.h"
#include "Fonts/FreeSansBold18pt7b.h"
#include "Fonts/FreeSansBold9pt7b.h"

BoardDisplay display;

#ifndef STOCK_SYMBOL
#define STOCK_SYMBOL "PYPL"
#endif

#ifndef QR_URL
#define QR_URL "https://www.wildideazone.com"
#endif

struct Weather {
  bool ok = false;
  float temperature = NAN;
  float feelsLike = NAN;
  float high = NAN;
  float low = NAN;
  int humidity = -1;
  float wind = NAN;
  int rainChance = -1;
  int weatherCode = -1;
  String sunrise;
  String sunset;
  String updatedAt;
  String error;
};

struct StockQuote {
  bool ok = false;
  float price = NAN;
  float previousClose = NAN;
  float changePct = NAN;
  String error;
};

static const char *weatherText(int code) {
  if (code == 0) return "Clear";
  if (code == 1) return "Mostly clear";
  if (code == 2) return "Partly cloudy";
  if (code == 3) return "Overcast";
  if (code == 45 || code == 48) return "Fog";
  if (code >= 51 && code <= 57) return "Drizzle";
  if (code >= 61 && code <= 67) return "Rain";
  if (code >= 71 && code <= 77) return "Snow";
  if (code >= 80 && code <= 82) return "Showers";
  if (code >= 85 && code <= 86) return "Snow showers";
  if (code >= 95 && code <= 99) return "Thunder";
  return "Weather";
}

static const char *vibeLine(const Weather &w) {
  if (w.rainChance >= 60) return "Pack jacket+umbrella";
  if (w.weatherCode >= 95) return "Stay inside if you can";
  if (w.weatherCode >= 71 && w.weatherCode <= 86) return "Snow day energy";
  if (w.weatherCode >= 61 && w.weatherCode <= 67) return "Wet sidewalks ahead";
  if (w.weatherCode == 45 || w.weatherCode == 48) return "Low visibility out";
  if (!isnan(w.feelsLike) && w.feelsLike <= 20.0f) return "Brutal wind chill";
  if (!isnan(w.feelsLike) && w.feelsLike <= 32.0f) return "Bundle up out there";
  if (!isnan(w.temperature) && w.temperature >= 85.0f) return "Hydrate & find shade";
  if (w.weatherCode == 0) return "Good night for stars";
  if (w.weatherCode <= 2) return "Nice air outside";
  return "Sleepy Ink listening";
}

static void showStatus(const char *line1, const char *line2 = nullptr) {
  display.landscape();
  display.clearMemory();
  display.setFont(&FreeSansBold9pt7b);
  display.setCursor(8, 28);
  display.print(line1);
  if (line2) {
    display.setFont(&FreeSans9pt7b);
    display.setCursor(8, 56);
    display.println(line2);
  }
  display.update();
}

static bool connectWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  const uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_TIMEOUT_MS) {
    delay(250);
  }
  return WiFi.status() == WL_CONNECTED;
}

static String shortTime(const String &iso) {
  const int t = iso.indexOf('T');
  if (t < 0 || t + 5 >= (int)iso.length()) return iso;
  return iso.substring(t + 1, t + 6);
}

static bool httpsGet(const String &url, String &bodyOut, const char *userAgent = nullptr) {
  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.setConnectTimeout(15000);
  http.setTimeout(15000);
  if (!http.begin(client, url)) {
    return false;
  }
  if (userAgent) {
    http.addHeader("User-Agent", userAgent);
  }

  const int code = http.GET();
  if (code != HTTP_CODE_OK) {
    bodyOut = String("HTTP ") + code;
    http.end();
    return false;
  }

  bodyOut = http.getString();
  http.end();
  return true;
}

static Weather fetchWeather() {
  Weather w;
  if (WiFi.status() != WL_CONNECTED) {
    w.error = "WiFi failed";
    return w;
  }

  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") +
               String(LATITUDE, 4) + "&longitude=" + String(LONGITUDE, 4) +
               "&current=temperature_2m,relative_humidity_2m,apparent_temperature,"
               "weather_code,wind_speed_10m"
               "&daily=temperature_2m_max,temperature_2m_min,sunrise,sunset,"
               "precipitation_probability_max"
               "&forecast_days=1&timezone=auto";
  if (USE_IMPERIAL) {
    url += "&temperature_unit=fahrenheit&wind_speed_unit=mph";
  }

  String body;
  if (!httpsGet(url, body)) {
    w.error = body.length() ? body : "HTTP begin failed";
    return w;
  }

  JsonDocument doc;
  if (deserializeJson(doc, body)) {
    w.error = "JSON parse error";
    return w;
  }

  JsonObject current = doc["current"];
  JsonObject daily = doc["daily"];
  if (current.isNull()) {
    w.error = "No current data";
    return w;
  }

  w.temperature = current["temperature_2m"] | NAN;
  w.feelsLike = current["apparent_temperature"] | NAN;
  w.humidity = current["relative_humidity_2m"] | -1;
  w.wind = current["wind_speed_10m"] | NAN;
  w.weatherCode = current["weather_code"] | -1;
  w.updatedAt = current["time"] | "";

  if (!daily.isNull()) {
    w.high = daily["temperature_2m_max"][0] | NAN;
    w.low = daily["temperature_2m_min"][0] | NAN;
    w.rainChance = daily["precipitation_probability_max"][0] | -1;
    w.sunrise = daily["sunrise"][0] | "";
    w.sunset = daily["sunset"][0] | "";
  }

  w.ok = true;
  return w;
}

static StockQuote fetchStock(const char *symbol) {
  StockQuote q;
  if (WiFi.status() != WL_CONNECTED) {
    q.error = "WiFi failed";
    return q;
  }

  const String url = String("https://query1.finance.yahoo.com/v8/finance/chart/") +
                     symbol + "?interval=1d&range=1d";

  String body;
  if (!httpsGet(url, body, "Mozilla/5.0 SleepyInk/1.0")) {
    q.error = body.length() ? body : "stock HTTP failed";
    return q;
  }

  JsonDocument doc;
  if (deserializeJson(doc, body)) {
    q.error = "stock JSON error";
    return q;
  }

  JsonObject meta = doc["chart"]["result"][0]["meta"];
  if (meta.isNull()) {
    q.error = "no stock meta";
    return q;
  }

  q.price = meta["regularMarketPrice"] | NAN;
  q.previousClose = meta["chartPreviousClose"] | NAN;
  if (isnan(q.previousClose)) {
    q.previousClose = meta["previousClose"] | NAN;
  }
  if (!isnan(q.price) && !isnan(q.previousClose) && q.previousClose != 0.0f) {
    q.changePct = ((q.price - q.previousClose) / q.previousClose) * 100.0f;
  }
  q.ok = !isnan(q.price);
  if (!q.ok) q.error = "no price";
  return q;
}

static void drawQrCode(int originX, int originY, uint8_t scale) {
  QRCode qrcode;
  uint8_t qrcodeData[qrcode_getBufferSize(3)];
  if (qrcode_initText(&qrcode, qrcodeData, 3, ECC_LOW, QR_URL) != 0) {
    display.setFont(&FreeSans9pt7b);
    display.setCursor(originX, originY + 20);
    display.print("QR err");
    return;
  }

  const int quiet = scale;
  const int sizePx = qrcode.size * scale;
  display.fillRect(originX, originY, sizePx + 2 * quiet, sizePx + 2 * quiet, WHITE);

  for (uint8_t y = 0; y < qrcode.size; y++) {
    for (uint8_t x = 0; x < qrcode.size; x++) {
      if (qrcode_getModule(&qrcode, x, y)) {
        display.fillRect(originX + quiet + x * scale, originY + quiet + y * scale, scale,
                         scale, BLACK);
      }
    }
  }
}

static void drawDashboard(const Weather &w, const StockQuote &stock) {
  const char unit = USE_IMPERIAL ? 'F' : 'C';
  const char *windUnit = USE_IMPERIAL ? "mph" : "km/h";

  display.landscape();
  display.clearMemory();
  display.fastmodeOff();

  const int qrScale = 2;
  const int qrOriginX = 186;
  const int qrOriginY = 2;
  drawQrCode(qrOriginX, qrOriginY, qrScale);

  display.setFont(&FreeSansBold9pt7b);
  display.setCursor(4, 14);
  display.print(LOCATION_NAME);

  display.setFont(&FreeSans9pt7b);
  display.setCursor(100, 14);
  display.print(weatherText(w.weatherCode));

  char tempBuf[16];
  snprintf(tempBuf, sizeof(tempBuf), "%.0f%c", w.temperature, unit);
  display.setFont(&FreeSansBold18pt7b);
  display.setCursor(4, 48);
  display.print(tempBuf);

  display.setFont(&FreeSans9pt7b);
  char feelsBuf[28];
  snprintf(feelsBuf, sizeof(feelsBuf), "feels %.0f  H%.0f/L%.0f", w.feelsLike, w.high, w.low);
  display.setCursor(4, 66);
  display.print(feelsBuf);

  char midBuf[40];
  snprintf(midBuf, sizeof(midBuf), "rain %d%%  ^%s v%s", w.rainChance,
           shortTime(w.sunrise).c_str(), shortTime(w.sunset).c_str());
  display.setCursor(4, 84);
  display.print(midBuf);

  char detail[36];
  snprintf(detail, sizeof(detail), "%d%%  %.0f%s  %s", w.humidity, w.wind, windUnit,
           shortTime(w.updatedAt).c_str());
  display.setCursor(4, 102);
  display.print(detail);

  display.setFont(&FreeSansBold9pt7b);
  display.setCursor(4, 118);
  if (stock.ok) {
    char stockBuf[36];
    if (!isnan(stock.changePct)) {
      snprintf(stockBuf, sizeof(stockBuf), "%s $%.2f%+0.1f%%", STOCK_SYMBOL, stock.price,
               stock.changePct);
    } else {
      snprintf(stockBuf, sizeof(stockBuf), "%s $%.2f", STOCK_SYMBOL, stock.price);
    }
    display.print(stockBuf);
  } else {
    display.print(vibeLine(w));
  }

  display.update();
}

static void drawError(const String &msg) {
  display.landscape();
  display.clearMemory();
  display.setFont(&FreeSansBold9pt7b);
  display.setCursor(8, 28);
  display.print("Sleepy Ink");
  display.setFont(&FreeSans9pt7b);
  display.setCursor(8, 56);
  display.println(msg);
  display.setCursor(8, 80);
  display.println("Sleeping 1h...");
  display.update();
}

static void goToSleep() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  delay(50);

  Platform::prepareToSleep();
  esp_sleep_enable_timer_wakeup(SLEEP_SECONDS * 1000000ULL);
  esp_deep_sleep_start();
}

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println();
  Serial.println("Sleepy Ink boot");

  showStatus("Sleepy Ink", "Connecting WiFi...");

  if (!connectWifi()) {
    drawError("WiFi failed");
    goToSleep();
  }

  Serial.printf("WiFi OK  IP=%s\n", WiFi.localIP().toString().c_str());
  showStatus("Sleepy Ink", "Fetching weather...");

  const Weather weather = fetchWeather();
  if (!weather.ok) {
    Serial.println(weather.error);
    drawError(weather.error);
    goToSleep();
  }

  showStatus("Sleepy Ink", "Fetching PYPL...");
  const StockQuote stock = fetchStock(STOCK_SYMBOL);
  if (stock.ok) {
    Serial.printf("%s $%.2f (%+.2f%%)\n", STOCK_SYMBOL, stock.price, stock.changePct);
  } else {
    Serial.printf("Stock unavailable: %s\n", stock.error.c_str());
  }

  Serial.printf("QR -> %s\n", QR_URL);
  Serial.printf("%.1f feels=%.1f H=%.1f L=%.1f rain=%d%%\n", weather.temperature,
                weather.feelsLike, weather.high, weather.low, weather.rainChance);
  drawDashboard(weather, stock);
  goToSleep();
}

void loop() {
  // Never reached — deep sleep restarts into setup().
}

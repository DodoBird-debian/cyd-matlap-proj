#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <soc/soc.h>
#include <soc/spi_reg.h>

#include "../../include/DeviceConfig.h"
#include "DeviceSupport.h"
#include "TouchAccuracy.h"

TFT_eSPI tft;
XPT2046_Touchscreen touch(33, 36);
Preferences prefs;
device::Settings display = config::defaults();
bool swapXY = true, down = false, dirty = false, haveLimits = false, ready = false;
bool streaming = false, overflow = false;
int minX = 4095, maxX = 0, minY = 4095, maxY = 0;
int rawX = -1, rawY = -1, pressure = 0, pixelX = -1, pixelY = -1;
int previousX = -1, previousY = -1;
int accuracyTarget = -1, errorX = 0, errorY = 0;
uint32_t points = 0, strokes = 0, lastPoint = 0, lastSave = 0, lastHud = 0, lastPrint = 0;
String line;
constexpr uint16_t Colors[] = {TFT_CYAN, TFT_GREEN, TFT_YELLOW, TFT_MAGENTA, TFT_WHITE};
uint16_t ink = TFT_CYAN;
uint64_t record() {
  if (!haveLimits)
    return 0;
  return (uint64_t(0x5443) << 48) | (uint64_t(minX) << 36) | (uint64_t(maxX) << 24) |
         (uint64_t(minY) << 12) | uint64_t(maxY);
}
bool loadRecord(uint64_t value) {
  if ((value >> 48) != 0x5443)
    return false;
  int x0 = (value >> 36) & 4095, x1 = (value >> 24) & 4095;
  int y0 = (value >> 12) & 4095, y1 = value & 4095;
  if (x0 > x1 || y0 > y1)
    return false;
  minX = x0;
  maxX = x1;
  minY = y0;
  maxY = y1;
  haveLimits = true;
  return true;
}
bool save() {
  lastSave = millis();
  if (!ready)
    return false;
  uint64_t value = record();
  if (prefs.putULong64("limits", value) != sizeof(value) ||
      prefs.getULong64("limits", ~value) != value)
    return false;
  dirty = false;
  lastSave = millis();
  return true;
}
void label(int x, int y, const String& text, int size = 1, uint16_t color = TFT_WHITE) {
  tft.setTextFont(1);
  tft.setTextSize(size);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(color, TFT_BLACK);
  tft.drawString(text, x, y);
}
void hud() {
  tft.fillRect(0, 0, 320, 64, TFT_BLACK);
  label(5, 3, "TOUCH TRACE", 2, TFT_GREEN);
  label(165, 8, swapXY ? "SWAP XY: ON" : "SWAP XY: OFF", 1, TFT_CYAN);
  label(5, 25, "RAW X " + String(rawX) + "  Y " + String(rawY) + "  Z " + String(pressure));
  label(5, 38,
        haveLimits ? "EVER X " + String(minX) + ".." + String(maxX) + "   Y " + String(minY) +
                         ".." + String(maxY)
                   : "EVER X --..--   Y --..--");
  label(5, 51,
        "PX " + String(pixelX) + "," + String(pixelY) + "   points " + String(points) +
            (dirty ? "  SAVING" : "  SAVED"));
  tft.drawFastHLine(0, 64, 320, 0x4208);
}
void targets() {
  for (int i = 0; i < 9; ++i) {
    auto target = touchtest::Targets[i];
    uint16_t color = i == accuracyTarget ? TFT_YELLOW : 0x7BEF;
    tft.drawCircle(target.x, target.y, 7, color);
    tft.drawFastHLine(target.x - 10, target.y, 21, color);
    tft.drawFastVLine(target.x, target.y - 10, 21, color);
    label(target.x + 10, target.y - 10, String(i + 1), 1, color);
  }
}
void accuracy() {
  tft.fillRect(0, 230, 320, 10, TFT_BLACK);
  if (accuracyTarget < 0)
    label(5, 231, "Tap targets 1..9 to check accuracy.", 1, TFT_GREEN);
  else {
    float error = std::sqrt(float(errorX * errorX + errorY * errorY));
    label(5, 231,
          "T" + String(accuracyTarget + 1) + " dx=" + String(errorX) + " dy=" + String(errorY) +
              " error=" + String(error, 1) + "px",
          1, TFT_YELLOW);
  }
}
void clearInk() {
  tft.fillScreen(TFT_BLACK);
  for (int x = 16; x < 320; x += 32)
    for (int y = 80; y < 224; y += 32) tft.drawPixel(x, y, 0x4208);
  accuracyTarget = -1;
  down = false;
  targets();
  accuracy();
  previousX = previousY = -1;
  hud();
}
void status() {
  Serial.printf(
      "TOUCHSTAT swap=%d raw_x=%d raw_y=%d z=%d px=%d py=%d "
      "have=%d min_x=%d max_x=%d min_y=%d max_y=%d points=%u strokes=%u dirty=%d heap=%u "
      "target=%d dx=%d dy=%d\n",
      swapXY, rawX, rawY, pressure, pixelX, pixelY, haveLimits, haveLimits ? minX : -1,
      haveLimits ? maxX : -1, haveLimits ? minY : -1, haveLimits ? maxY : -1, unsigned(points),
      unsigned(strokes), dirty, ESP.getFreeHeap(), accuracyTarget + 1, errorX, errorY);
}
void point(int x, int y, int z, bool measured) {
  if (x < 0 || x > 4095 || y < 0 || y > 4095 || z < 400 || z > 8190)
    return;
  device::Point mapped;
  auto calibration = touchtest::calibration(swapXY, display.calibration.referenceRotation);
  if (!device::mapTouch(calibration, display.screenRotation, x, y, mapped))
    return;
  rawX = x;
  rawY = y;
  pressure = z;
  pixelX = mapped.x;
  pixelY = mapped.y;
  if (measured) {
    if (!down || accuracyTarget < 0) {
      accuracyTarget = touchtest::nearest(pixelX, pixelY);
      targets();
    }
    errorX = pixelX - touchtest::Targets[accuracyTarget].x;
    errorY = pixelY - touchtest::Targets[accuracyTarget].y;
    accuracy();
    if (!haveLimits || x < minX || x > maxX || y < minY || y > maxY) {
      minX = std::min(minX, x);
      maxX = std::max(maxX, x);
      minY = std::min(minY, y);
      maxY = std::max(maxY, y);
      haveLimits = dirty = true;
    }
    ++points;
  }
  if (!down || !measured) {
    ink = Colors[strokes % 5];
    if (measured)
      ++strokes;
  }
  uint32_t now = millis();
  if (measured && down && previousX >= 0 && now - lastPoint < 150 &&
      abs(pixelX - previousX) < 100 && abs(pixelY - previousY) < 100)
    tft.drawLine(previousX, previousY, pixelX, pixelY, ink);
  tft.fillCircle(pixelX, pixelY, 2, ink);
  if (measured) {
    previousX = pixelX;
    previousY = pixelY;
    lastPoint = now;
    down = true;
  }
  if (streaming && now - lastPrint >= 100) {
    lastPrint = now;
    status();
  }
}
void prepareTouch() {
  digitalWrite(TFT_CS, HIGH);
  SET_PERI_REG_MASK(SPI_USER_REG(HSPI), SPI_USR_MOSI | SPI_USR_MISO | SPI_DOUTDIN);
}
void screen() {
  streaming = false;
  Serial.print("P6\n320 240\n255\n");
  uint8_t row[960];
  for (int y = 0; y < 240; ++y) {
    tft.readRectRGB(0, y, 320, 1, row);
    Serial.write(row, sizeof row);
    delay(1);
  }
  Serial.flush();
}
bool twoNumbers(const String& value, int& x, int& y) {
  const char* cursor = strchr(value.c_str(), ' ');
  if (!cursor)
    return false;
  for (int* output : {&x, &y}) {
    if (*cursor != ' ' && *cursor != '\t')
      return false;
    while (*cursor == ' ' || *cursor == '\t') ++cursor;
    if (*cursor < '0' || *cursor > '9')
      return false;
    int n = 0;
    while (*cursor >= '0' && *cursor <= '9') {
      n = n * 10 + (*cursor++ - '0');
      if (n > 4095)
        return false;
    }
    *output = n;
  }
  return !*cursor;
}
void command(String value) {
  value.trim();
  int x = 0, y = 0;
  if (value == "STATUS")
    status();
  else if (value == "CLEAR") {
    clearInk();
    Serial.println("CLEAR OK; lifetime limits retained");
  } else if (value == "SAVE") {
    Serial.println(save() ? "SAVE OK" : "SAVE ERROR");
    status();
  } else if (value == "RESET LIMITS") {
    minX = minY = 4095;
    maxX = maxY = 0;
    haveLimits = false;
    dirty = true;
    Serial.println(save() ? "RESET LIMITS OK" : "RESET LIMITS ERROR");
    hud();
  } else if (value == "SWAP ON" || value == "SWAP OFF") {
    bool next = value == "SWAP ON";
    if (ready && prefs.putBool("swap", next) == sizeof(bool)) {
      swapXY = next;
      down = false;
      clearInk();
      Serial.println("SWAP OK");
      status();
    } else
      Serial.println("SWAP ERROR");
  } else if (value.startsWith("DOT ") && twoNumbers(value, x, y)) {
    point(x, y, 600, false);
    hud();
    tft.fillCircle(pixelX, pixelY, 2, TFT_CYAN);
    Serial.println("DOT OK (synthetic; lifetime limits unchanged)");
    status();
  } else if (value == "STREAM ON" || value == "STREAM OFF") {
    streaming = value == "STREAM ON";
    Serial.println("STREAM OK");
  } else if (value == "SCREEN")
    screen();
  else if (value == "HELP")
    Serial.println(
        "STATUS | CLEAR | SAVE | RESET LIMITS | SWAP ON/OFF | STREAM ON/OFF | DOT rawX rawY | "
        "SCREEN");
  else
    Serial.println("ERROR invalid command");
}
void setup() {
  Serial.begin(115200);
  for (int pin : {17, 4, 16}) {
    digitalWrite(pin, HIGH);
    pinMode(pin, OUTPUT);
  }
  pinMode(33, OUTPUT);
  digitalWrite(33, HIGH);
  Preferences original;
  if (original.begin("minimat", true)) {
    device::StoredSettings stored;
    if (original.getBytesLength("device") == sizeof stored &&
        original.getBytes("device", &stored, sizeof stored) == sizeof stored) {
      device::Settings saved;
      if (stored.decode(uint32_t(stored.words[2]), saved)) {
        display = saved;
        if (uint32_t(stored.words[2]) != config::profile())
          display.calibration = config::TouchCalibration;
      }
    }
    original.end();
  }
  tft.init();
  tft.setRotation(display.screenRotation);
  tft.invertDisplay(display.inverted);
  ledcSetup(0, 5000, 8);
  ledcAttachPin(TFT_BL, 0);
  ledcWrite(0, 180);
  touch.begin(tft.getSPIinstance());
  touch.setRotation(config::TouchRotation);
  ready = prefs.begin("cyd-touch", false);
  swapXY = ready ? prefs.getBool("swap", true) : true;
  if (ready)
    loadRecord(prefs.getULong64("limits", 0));
  clearInk();
  Serial.printf(
      "CONFIG screen=%d ref=%d raw_x0=%d raw_x1=%d raw_y0=%d raw_y1=%d touch_rotation=%d\n",
      display.screenRotation, display.calibration.referenceRotation, touchtest::RawXMin,
      touchtest::RawXMax, touchtest::RawYMin, touchtest::RawYMax, config::TouchRotation);
  Serial.println("CYD TOUCH TRACE READY; HELP for commands.");
  status();
}
void loop() {
  while (Serial.available()) {
    char c = char(Serial.read());
    if (c == '\r')
      continue;
    if (c == '\n') {
      if (overflow)
        Serial.println("ERROR command too long");
      else if (line.length())
        command(line);
      line = "";
      overflow = false;
    } else if (!overflow && c >= 32) {
      if (line.length() >= 96) {
        overflow = true;
        line = "";
      } else
        line += c;
    }
  }
  uint32_t now = millis();
  bool touched = false;
  if (digitalRead(36) == LOW) {
    prepareTouch();
    if (touch.touched()) {
      auto p = touch.getPoint();
      if (p.z >= 400 && p.z <= 8190) {
        point(p.x, p.y, p.z, true);
        touched = true;
      }
    }
  }
  if (!touched) {
    down = false;
    previousX = previousY = -1;
  }
  if (dirty && (now - lastSave >= 5000 || (!down && now - lastSave >= 1000)))
    save();
  if (now - lastHud >= 125) {
    lastHud = now;
    hud();
    if (down)
      tft.fillCircle(pixelX, pixelY, 2, ink);
  }
  delay(8);
}

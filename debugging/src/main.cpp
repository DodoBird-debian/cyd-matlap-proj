#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <soc/gpio_reg.h>
#include <soc/soc.h>
#include <soc/spi_reg.h>

#include "../../include/DeviceConfig.h"
#include "DeviceSupport.h"

TFT_eSPI tft;
XPT2046_Touchscreen touch(33, 36);
Preferences prefs;
constexpr int LdrPin = 34;
constexpr int LedPins[] = {17, 4, 16};
constexpr const char* LedNames[] = {"GREEN", "RED", "BLUE"};
int adcDb = 0;
constexpr uint16_t Background = TFT_BLACK, Panel = 0x2104, Accent = TFT_GREEN;
bool leds[3] = {}, pressed = false, streaming = false, prefsReady = false;
bool overflow = false, capturing = false;
int raw = 0, millivolts = 0, minimum = 4095, maximum = 0;
int savedLow = -1, savedHigh = -1;
uint32_t samples = 0, lastSample = 0, lastDraw = 0, lastStream = 0, lastPress = 0;
device::Settings display = config::defaults();
String line, message = "Cover / illuminate LDR, then SAVE";

bool validRange(int low, int high) {
  return low >= 0 && low <= 4095 && high >= 0 && high <= 4095 && high - low >= 32;
}
void label(int x, int y, const String& value, int size = 1, uint16_t color = TFT_WHITE) {
  tft.setTextFont(1);
  tft.setTextSize(size);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(color, Background);
  tft.drawString(value, x, y);
}
void button(int index, int y, int height, const String& first, const String& second = "",
            bool active = false) {
  int x = 8 + index * 104;
  uint16_t color = active ? Accent : Panel;
  tft.fillRoundRect(x, y, 96, height, 4, color);
  tft.setTextFont(1);
  tft.setTextSize(second.length() ? 2 : 1);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(active ? TFT_BLACK : TFT_WHITE, color);
  tft.drawString(first, x + 48, y + (second.length() ? 15 : height / 2));
  if (second.length()) {
    tft.setTextSize(1);
    tft.drawString(second, x + 48, y + 35);
  }
}
void drawLeds() {
  for (int i = 0; i < 3; ++i)
    button(i, 138, 47, LedNames[i], "IO" + String(LedPins[i]) + (leds[i] ? " ON/LOW" : " OFF/HIGH"),
           leds[i]);
}
void drawMessage() {
  tft.fillRect(0, 231, 320, 9, Background);
  label(6, 232, message.substring(0, 51), 1, Accent);
}
void drawReadings() {
  tft.fillRect(0, 28, 320, 105, Background);
  label(8, 30, "GPIO34 LDR / 16-sample average");
  label(8, 48, String(raw), 3, Accent);
  label(112, 53,
        raw == 0      ? String("FLOOR")
        : raw == 4095 ? String("CEILING")
                      : String(millivolts) + " mV",
        2);
  label(226, 46, "MIN " + String(minimum));
  label(226, 63, "MAX " + String(maximum));
  tft.fillRect(8, 83, 304, 9, Panel);
  tft.fillRect(8, 83, raw * 304 / 4095, 9, Accent);
  tft.drawFastVLine(8 + minimum * 303 / 4095, 81, 13, TFT_CYAN);
  tft.drawFastVLine(8 + maximum * 303 / 4095, 81, 13, TFT_YELLOW);
  label(8, 102,
        raw == 0      ? "ADC floor: cover LDR to raise reading."
        : raw == 4095 ? "ADC ceiling: illuminate the LDR."
                      : "Brighter -> lower ADC. Dark=max.");
  label(8, 117,
        "Span " + String(maximum - minimum) + "  Saved " +
            (savedLow < 0 ? String("none") : String(savedLow) + ".." + String(savedHigh)));
}
void draw() {
  tft.fillScreen(Background);
  label(8, 5, "LDR / LED TEST", 2, Accent);
  label(226, 9, "ADC " + (adcDb == 2 ? String("2.5") : String(adcDb)) + " dB");
  drawReadings();
  drawLeds();
  button(0, 196, 30, "RESET MIN/MAX");
  button(1, 196, 30, "SAVE RANGE");
  button(2, 196, 30, "ALL OFF");
  drawMessage();
}
void setLed(int index, bool on) {
  leds[index] = on;
  digitalWrite(LedPins[index], on ? LOW : HIGH);
}
void allOff() {
  for (int i = 0; i < 3; ++i) setLed(i, false);
  drawLeds();
}
void resetRange() {
  minimum = maximum = raw;
  message = "Range reset. Cover, then illuminate sensor.";
  drawReadings();
  drawMessage();
}
bool saveRange(int low, int high) {
  if (!validRange(low, high)) {
    message = "Need range of 32+ counts. Cover / shine light.";
    drawMessage();
    return false;
  }
  uint32_t packed = 0xCA000000u | uint32_t(high << 12) | uint32_t(low);
  if (!prefsReady || prefs.putUInt(("range" + String(adcDb)).c_str(), packed) != sizeof(packed)) {
    message = "Save failed. Range remains in RAM.";
    drawMessage();
    return false;
  }
  savedLow = low;
  savedHigh = high;
  message = "Saved. Bright=" + String(low) + " dark=" + String(high);
  drawReadings();
  drawMessage();
  return true;
}
void sample();
void setAdc(int db) {
  adcDb = db;
  analogSetPinAttenuation(LdrPin, db == 0   ? ADC_0db
                                  : db == 2 ? ADC_2_5db
                                  : db == 6 ? ADC_6db
                                            : ADC_11db);
  analogRead(LdrPin);  // Discard first conversion after changing attenuation.
  uint32_t packed = prefsReady ? prefs.getUInt(("range" + String(adcDb)).c_str(), 0) : 0;
  if (prefsReady && adcDb == 11 && !prefs.isKey("range11") && prefs.isKey("range"))
    packed = prefs.getUInt("range", 0);
  int lo = int(packed & 4095), hi = int((packed >> 12) & 4095);
  savedLow = savedHigh = -1;
  if ((packed >> 24) == 0xCA && validRange(lo, hi)) {
    savedLow = lo;
    savedHigh = hi;
  }
  minimum = 4095;
  maximum = 0;
  sample();
  message = "ADC " + String(db) + " dB; fresh range for this mode.";
  draw();
}
void tap(int x, int y) {
  if (x >= 216 && y < 26) {
    setAdc(adcDb == 0 ? 2 : adcDb == 2 ? 6 : adcDb == 6 ? 11 : 0);
    return;
  }
  if (x < 8 || x >= 312)
    return;
  int index = (x - 8) / 104;
  if (index >= 3 || x - (8 + index * 104) >= 96)
    return;
  if (y >= 138 && y < 185) {
    setLed(index, !leds[index]);
    message = "IO" + String(LedPins[index]) + (leds[index] ? " ON (LOW)" : " OFF (HIGH)");
    drawLeds();
    drawMessage();
  } else if (y >= 196 && y < 226) {
    if (index == 0)
      resetRange();
    if (index == 1)
      saveRange(minimum, maximum);
    if (index == 2) {
      allOff();
      message = "All three LEDs OFF (HIGH).";
      drawMessage();
    }
  }
}
void sample() {
  unsigned sum = 0, mv = 0;
  for (int i = 0; i < 16; ++i) sum += analogRead(LdrPin);
  for (int i = 0; i < 4; ++i) mv += analogReadMilliVolts(LdrPin);
  raw = int((sum + 8) / 16);
  millivolts = int((mv + 2) / 4);
  minimum = std::min(minimum, raw);
  maximum = std::max(maximum, raw);
  ++samples;
}
void status() {
  unsigned outputs = REG_READ(GPIO_OUT_REG);
  Serial.printf(
      "DEBUG raw=%d mv=%d min=%d max=%d span=%d saved_low=%d saved_high=%d "
      "mask=%d levels=%d,%d,%d samples=%u heap=%u floor=%d ceiling=%d atten=%d swap=%d\n",
      raw, millivolts, minimum, maximum, maximum - minimum, savedLow, savedHigh,
      int(leds[0]) | (int(leds[1]) << 1) | (int(leds[2]) << 2), int((outputs >> 17) & 1),
      int((outputs >> 4) & 1), int((outputs >> 16) & 1), unsigned(samples), ESP.getFreeHeap(),
      int(raw == 0), int(raw == 4095), adcDb, int(display.calibration.swapAxes));
}
void prepareTouch() {
  digitalWrite(TFT_CS, HIGH);
  SET_PERI_REG_MASK(SPI_USER_REG(HSPI), SPI_USR_MOSI | SPI_USR_MISO | SPI_DOUTDIN);
}
void screen() {
  // Disable the optional stream so no text can interrupt the binary payload.
  streaming = false;
  capturing = true;
  Serial.print("P6\n320 240\n255\n");
  uint8_t row[320 * 3];
  for (int y = 0; y < 240; ++y) {
    tft.readRectRGB(0, y, 320, 1, row);
    Serial.write(row, sizeof row);
    delay(1);
  }
  Serial.flush();
  capturing = false;
}
// All command numbers are bounded before arithmetic/casting; reject signs,
// overflowing digit strings, missing arguments and trailing junk.
bool twoNumbers(const String& value, int& first, int& second) {
  const char* cursor = strchr(value.c_str(), ' ');
  if (!cursor)
    return false;
  for (int* result : {&first, &second}) {
    if (*cursor != ' ' && *cursor != '\t')
      return false;
    while (*cursor == ' ' || *cursor == '\t') ++cursor;
    if (*cursor < '0' || *cursor > '9')
      return false;
    int number = 0;
    while (*cursor >= '0' && *cursor <= '9') {
      number = number * 10 + (*cursor++ - '0');
      if (number > 4095)
        return false;
    }
    *result = number;
  }
  return !*cursor;
}
void command(String value) {
  value.trim();
  int pin = 0, on = 0, x = 0, y = 0, low = 0, high = 0;
  if (value == "STATUS")
    status();
  else if (value == "ATTEN 0" || value == "ATTEN 2" || value == "ATTEN 6" || value == "ATTEN 11") {
    setAdc(value.substring(6).toInt());
    Serial.println("ATTEN OK");
    status();
  } else if (value == "RESET") {
    resetRange();
    Serial.println("RESET OK");
  } else if (value == "OFF") {
    allOff();
    Serial.println("OFF OK");
  } else if (value == "SAVE")
    Serial.println(saveRange(minimum, maximum) ? "SAVE OK" : "SAVE ERROR");
  else if (value == "CLEAR SAVED") {
    bool ok = prefsReady && (!prefs.isKey(("range" + String(adcDb)).c_str()) ||
                             prefs.remove(("range" + String(adcDb)).c_str()));
    if (ok && adcDb == 11 && prefs.isKey("range"))
      ok = prefs.remove("range");
    if (ok) {
      savedLow = savedHigh = -1;
      message = "Saved range cleared.";
      drawReadings();
      drawMessage();
    }
    Serial.println(ok ? "CLEAR OK" : "CLEAR ERROR");
  } else if (value.startsWith("CAL ") && twoNumbers(value, low, high)) {
    Serial.println(saveRange(low, high) ? "CAL OK" : "CAL ERROR");
  } else if (value.startsWith("LED ") && twoNumbers(value, pin, on) && (on == 0 || on == 1)) {
    int index = -1;
    for (int i = 0; i < 3; ++i)
      if (LedPins[i] == pin)
        index = i;
    if (index < 0)
      Serial.println("ERROR use GPIO17, GPIO4 or GPIO16");
    else {
      setLed(index, on);
      drawLeds();
      Serial.println("LED OK");
      status();
    }
  } else if (value.startsWith("TAP ") && twoNumbers(value, x, y) && x >= 0 && x < 320 && y >= 0 &&
             y < 240) {
    tap(x, y);
    Serial.println("TAP OK");
    status();
  } else if (value == "TOUCH") {
    prepareTouch();
    auto point = touch.getPoint();
    Serial.printf("TOUCH raw_x=%d raw_y=%d pressure=%d irq=%d\n", point.x, point.y, point.z,
                  digitalRead(36));
  } else if (value == "SCREEN")
    screen();
  else if (value == "STREAM ON" || value == "STREAM OFF") {
    streaming = value == "STREAM ON";
    Serial.println("STREAM OK");
  } else if (value == "HELP") {
    Serial.println(
        "STATUS | RESET | SAVE | CAL low high | CLEAR SAVED | LED pin 0/1 | OFF | TAP x y | TOUCH "
        "| SCREEN | STREAM ON/OFF | ATTEN 0/2/6/11");
  } else
    Serial.println("ERROR invalid command; HELP lists commands");
}
void readSerial() {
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
    } else if (!overflow && (c >= 32 || c == '\t')) {
      if (line.length() >= 96) {
        overflow = true;
        line = "";
      } else
        line += c;
    }
  }
}
void setup() {
  Serial.begin(115200);
  for (int pin : LedPins) {
    digitalWrite(pin, HIGH);
    pinMode(pin, OUTPUT);
  }
  pinMode(33, OUTPUT);
  digitalWrite(33, HIGH);
  pinMode(LdrPin, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(LdrPin, ADC_0db);
  // Read existing display/touch settings without writing the interpreter namespace.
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
  display.calibration.swapAxes = true;
  tft.init();
  tft.setRotation(display.screenRotation);
  tft.invertDisplay(display.inverted);
  ledcSetup(0, 5000, 8);
  ledcAttachPin(TFT_BL, 0);
  ledcWrite(0, 180);
  touch.begin(tft.getSPIinstance());
  touch.setRotation(config::TouchRotation);
  prefsReady = prefs.begin("cyd-debug", false);
  uint32_t packed = prefsReady ? prefs.getUInt(("range" + String(adcDb)).c_str(), 0) : 0;
  if (prefsReady && adcDb == 11 && !prefs.isKey("range11") && prefs.isKey("range"))
    packed = prefs.getUInt("range", 0);
  int lo = int(packed & 4095), hi = int((packed >> 12) & 4095);
  if ((packed >> 24) == 0xCA && validRange(lo, hi)) {
    savedLow = lo;
    savedHigh = hi;
  }
  sample();
  draw();
  Serial.println("CYD HARDWARE DEBUG READY; HELP for commands.");
  status();
}
void loop() {
  readSerial();
  uint32_t now = millis();
  if (now - lastSample >= 40) {
    lastSample = now;
    sample();
  }
  if (!capturing && now - lastDraw >= 200) {
    lastDraw = now;
    drawReadings();
  }
  if (digitalRead(36) == LOW) {
    prepareTouch();
    bool down = touch.touched();
    if (down && !pressed && now - lastPress >= 150) {
      auto point = touch.getPoint();
      device::Point pixel;
      if (point.z >= 400 &&
          device::mapTouch(display.calibration, display.screenRotation, point.x, point.y, pixel)) {
        pressed = true;
        lastPress = now;
        tap(pixel.x, pixel.y);
      }
    } else if (!down)
      pressed = false;
  } else
    pressed = false;
  if (streaming && now - lastStream >= 500) {
    lastStream = now;
    status();
  }
  delay(5);
}

#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <soc/gpio_reg.h>
#include <soc/soc.h>
#include <soc/spi_reg.h>

#include <climits>
#include <memory>
#include <sstream>

#include "BuiltinLabs.h"
#include "DeviceConfig.h"
#include "LabGuides.h"
#include "MiniMat.h"
#include "PlotMath.h"
#include "UiSupport.h"
SET_LOOP_TASK_STACK_SIZE(32768);
TFT_eSPI tft;

XPT2046_Touchscreen touch(33, 36);
Preferences prefs;
mm::Engine engine;
uint16_t BG = 0x0842, PANEL = 0x18E5, INK = 0xEF7D, ACCENT = 0x05D6, MUTED = 0x8C91, GRID = 0x2104;
enum View {
  Editor,
  Result,
  Menu,
  Files,
  Labs,
  Name,
  Calibrate,
  Settings,
  Help,
  EditTools,
  Templates,
  Workspace,
  Matrix,
  Console,
  Guide
};
View view = Editor;
std::string editor, filename = "scratch.m", consoleText, status = "Ready", nameBuffer;
std::string inputBuffer, inputPrompt;
bool symbols = false, shift = false, dirty = false, fsReady = false, running = false,
     cancelRun = false, waitingInput = false;
size_t cursor = 0;
int topLine = 0, hscroll = 0, consoleScroll = 0, filePage = 0;
bool showConsole = false;
uint32_t editedAt = 0;
device::TouchPress touchPress;
ui::Editor editState;
ui::History commandHistory;
ui::PlotTools plotTools;
std::string commandBuffer, matrixName, errorFile, errorMessage;
int errorLine = 0, errorColumn = 0, workspacePage = 0, matrixRow = 0, matrixCol = 0;
int guideIndex = 0, parameterEdit = -1;
std::string guideValues[10];
bool originalReadOnly = false, errorNavigable = false;
struct EditorPreview {
  bool active = false, dirty = false, readOnly = false;
  std::string source, name;
  size_t cursor = 0;
} preview;
void restorePreview() {
  if (!preview.active)
    return;
  editor = std::move(preview.source);
  filename = std::move(preview.name);
  cursor = preview.cursor;
  dirty = preview.dirty;
  originalReadOnly = preview.readOnly;
  preview.active = false;
  topLine = hscroll = 0;
}
void executeConsole();
void goToError();
int editorRows() {
  return editState.keyboard ? 5 : 15;
}
int calStep = 0;
std::array<device::Point, 4> calSamples;
std::vector<std::string> files;
std::string serialLine, uploadBuffer, uploadName;
bool uploading = false, uploadFailed = false, lineOverflow = false;
const char* letters[3] = {"qwertyuiop", "asdfghjkl'", "zxcvbnm,.;"};
const char* symkeys[3] = {"1234567890", "+-*/^=()[]", "<>:&|~_\\%!"};
void draw();
void tap(int x, int y);
void command(const std::string& s);
void runScript(bool selftest = false);
void processSerial();
device::Settings deviceSettings = config::defaults();
device::Phase phase = device::Phase::Boot;
uint32_t phaseSince = 0, lastBrightnessSample = 0;
int brightnessDuty = 180, filteredAdc = -1;
void writeStatusLed() {
  if (!device::rgbEnabled(deviceSettings.rgb))
    return;
  auto color = device::phaseColor(phase, millis() - phaseSince);
  const int pins[] = {deviceSettings.rgb.red, deviceSettings.rgb.green, deviceSettings.rgb.blue};
  const bool values[] = {color.red, color.green, color.blue};
  for (int i = 0; i < 3; ++i)
    digitalWrite(pins[i], values[i] != deviceSettings.rgb.activeLow ? HIGH : LOW);
}
void setPhase(device::Phase next) {
  phase = next;
  phaseSince = millis();
  writeStatusLed();
}
void updateHardware() {
  if (phase == device::Phase::Success && millis() - phaseSince >= 1500)
    setPhase(device::Phase::Ready);
  writeStatusLed();
  auto& b = deviceSettings.brightness;
  if (millis() - lastBrightnessSample < 100)
    return;
  lastBrightnessSample = millis();
  int target = b.manualDuty;
  if (b.automatic && b.ldrPin >= 0) {
    int sample = analogRead(b.ldrPin);
    filteredAdc = filteredAdc < 0 ? sample : (filteredAdc * 7 + sample + 4) / 8;
    target = b.target(filteredAdc);
  }
  if (std::abs(target - brightnessDuty) >= 2) {
    brightnessDuty = target;
    ledcWrite(0, brightnessDuty);
  }
}
void configureHardware(const device::Settings& previous) {
  if (device::rgbEnabled(previous.rgb)) {
    for (int pin : {previous.rgb.red, previous.rgb.green, previous.rgb.blue}) {
      digitalWrite(pin, previous.rgb.activeLow ? HIGH : LOW);
      pinMode(pin, INPUT);
    }
  }
  if (device::rgbEnabled(deviceSettings.rgb)) {
    for (int pin : {deviceSettings.rgb.red, deviceSettings.rgb.green, deviceSettings.rgb.blue}) {
      digitalWrite(pin, deviceSettings.rgb.activeLow ? HIGH : LOW);
      pinMode(pin, OUTPUT);
    }
  }
  if (deviceSettings.brightness.ldrPin >= 0) {
    pinMode(deviceSettings.brightness.ldrPin, INPUT);
    analogSetPinAttenuation(deviceSettings.brightness.ldrPin, ADC_11db);
  }
  filteredAdc = -1;
  lastBrightnessSample = millis();
  brightnessDuty = deviceSettings.brightness.manualDuty;
  ledcWrite(0, brightnessDuty);
  tft.setRotation(deviceSettings.screenRotation);
  tft.invertDisplay(deviceSettings.inverted);
  if (deviceSettings.lightTheme) {
    BG = 0xF7BE;
    PANEL = 0xDEFB;
    INK = 0x1082;
    ACCENT = 0x04AC;
    MUTED = 0x4208;
    GRID = 0xCE59;
  } else {
    BG = 0x0842;
    PANEL = 0x18E5;
    INK = 0xEF7D;
    ACCENT = 0x05D6;
    MUTED = 0x8C91;
    GRID = 0x2104;
  }
  writeStatusLed();
}
bool saveDeviceSettings(const device::Settings& candidate) {
  if (!candidate.valid()) {
    status = "Invalid device configuration";
    setPhase(device::Phase::Error);
    return false;
  }
  auto blob = device::StoredSettings::encode(candidate, config::profile());
  setPhase(device::Phase::Saving);
  if (prefs.putBytes("device", &blob, sizeof blob) != sizeof blob) {
    status = "Device settings save failed";
    setPhase(device::Phase::Error);
    return false;
  }
  auto previous = deviceSettings;
  deviceSettings = candidate;
  configureHardware(previous);
  status = "Device settings saved";
  setPhase(device::Phase::Success);
  return true;
}
void loadDeviceSettings() {
  deviceSettings = config::defaults();
  device::StoredSettings blob;
  if (prefs.isKey("device") && prefs.getBytesLength("device") == sizeof blob) {
    prefs.getBytes("device", &blob, sizeof blob);
    device::Settings saved;
    uint32_t previousProfile = uint32_t(blob.words[2]);
    if (blob.decode(previousProfile, saved)) {
      bool legacy = previousProfile == config::legacyProfile();
      if (previousProfile != config::profile() && !legacy)
        saved.calibration = config::TouchCalibration;
      if (legacy && saved.brightness.ldrPin < 0 && saved.brightness.darkAdc == 300 &&
          saved.brightness.brightAdc == 3500) {
        saved.brightness.darkAdc = 4095;
        saved.brightness.brightAdc = 0;
      }
      deviceSettings = saved;
      if (previousProfile != config::profile()) {
        auto upgraded = device::StoredSettings::encode(deviceSettings, config::profile());
        if (prefs.putBytes("device", &upgraded, sizeof upgraded) != sizeof upgraded)
          Serial.println("Device settings migration will retry next boot");
      }
    } else
      Serial.println("Ignoring corrupt device settings; using static defaults");
  } else if (!prefs.isKey("device") && prefs.isKey("x0")) {
    device::Calibration legacy{prefs.getInt("x0", 200),
                               prefs.getInt("x1", 3800),
                               prefs.getInt("y0", 200),
                               prefs.getInt("y1", 3800),
                               false,
                               1};
    if (legacy.valid())
      deviceSettings.calibration = legacy;
  }
  if (!deviceSettings.valid()) {
    Serial.println("Invalid static device settings; using safe factory settings");
    deviceSettings = device::Settings{};
  }
}
void printDeviceSettings() {
  auto& c = deviceSettings.calibration;
  auto& r = deviceSettings.rgb;
  auto& b = deviceSettings.brightness;
  Serial.printf(
      "DEVICE rotation=%d touch_rotation=%d cal=%d,%d,%d,%d swap=%d reference=%d phase=%s "
      "rgb=%d,%d,%d active_low=%d led_enabled=%d ldr=%d dark=%d bright=%d auto=%d duty=%d adc=%d "
      "pwm=%u inversion=%d theme=%s auto_active=%d ldr_mode=%s gpio_outputs=%08x,%08x\n",
      deviceSettings.screenRotation, config::TouchRotation, c.x0, c.x1, c.y0, c.y1, c.swapAxes,
      c.referenceRotation, device::phaseName(phase), r.red, r.green, r.blue, r.activeLow,
      device::rgbEnabled(r), b.ldrPin, b.darkAdc, b.brightAdc, b.automatic, brightnessDuty,
      filteredAdc, ledcRead(0), deviceSettings.inverted,
      deviceSettings.lightTheme ? "light" : "dark", b.automatic && b.ldrPin >= 0,
      b.darkAdc > b.brightAdc ? "inverse" : "normal", unsigned(REG_READ(GPIO_ENABLE_REG)),
      unsigned(REG_READ(GPIO_ENABLE1_REG)));
}
void splashWait() {
  uint32_t start = millis();
  while (millis() - start < config::SplashMilliseconds) {
    updateHardware();
    delay(5);
  }
}
void drawSplashPage(int page) {
  tft.fillScreen(BG);
  tft.setTextSize(1);
  tft.setTextColor(ACCENT, BG);
  if (page == 0) {
    tft.setTextSize(2);
    tft.setTextColor(TFT_GREEN, BG);
    tft.drawCentreString(config::SplashTitle, 160, (240 - tft.fontHeight(2)) / 2, 2);
    tft.setTextSize(1);
  } else {
    tft.drawCentreString("by", 160, 26, 2);
    tft.setTextColor(INK, BG);
    int y = 120 - ((int(config::SplashNameCount) - 1) * 32 + tft.fontHeight(2)) / 2;
    for (const char* name : config::SplashNames) {
      tft.drawCentreString(name, 160, y, 2);
      y += 32;
    }
  }
}
void showSplash() {
  drawSplashPage(0);
  Serial.printf("SPLASH title at=%u duration=%u\n", millis(), config::SplashMilliseconds);
  splashWait();
  drawSplashPage(1);
  Serial.printf("SPLASH names at=%u duration=%u count=%u\n", millis(), config::SplashMilliseconds,
                config::SplashNameCount);
  splashWait();
}

bool validName(const std::string& n);
std::string readText(const std::string& name) {
  if (!validName(name) || !fsReady || !LittleFS.exists(("/" + name).c_str()))
    return "";
  File f = LittleFS.open(("/" + name).c_str(), "r");
  if (!f || f.size() > mm::MAX_SCRIPT)
    return "";
  std::string out;
  out.reserve(f.size());
  while (f.available()) out += char(f.read());
  return out;
}
bool validName(const std::string& n) {
  if (n.empty() || n.size() > 40)
    return false;
  for (char c : n)
    if (!isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-' && c != '.')
      return false;
  return n.find("..") == std::string::npos && n.front() != '.';
}
std::string scriptName(std::string n) {
  if (n.size() < 2 || n.substr(n.size() - 2) != ".m")
    n += ".m";
  return n;
}
bool writeText(const std::string& name, const std::string& s) {
  if (!fsReady || !validName(name) || s.size() > mm::MAX_SCRIPT)
    return false;
  std::string tmp = "/" + name + ".tmp", path = "/" + name;
  File f = LittleFS.open(tmp.c_str(), "w");
  if (!f)
    return false;
  size_t written = f.write((const uint8_t*)s.data(), s.size());
  f.flush();
  f.close();
  if (written != s.size()) {
    LittleFS.remove(tmp.c_str());
    return false;
  }
  return LittleFS.rename(tmp.c_str(), path.c_str());
}
bool recoveryPending() {
  return preview.active ? preview.dirty : dirty;
}
bool saveRecovery() {
  const auto& source = preview.active ? preview.source : editor;
  const auto& name = preview.active ? preview.name : filename;
  bool saved = writeText("autosave.m", source) && writeText("last.txt", name);
  if (preview.active)
    preview.dirty = !saved;
  else
    dirty = !saved;
  return saved;
}
void logText(const std::string& s) {
  Serial.print(s.c_str());
  consoleText += s;
  if (consoleText.size() > 6000)
    consoleText.erase(0, consoleText.size() - 6000);
}
bool saveBeforeExecution() {
  if (!recoveryPending())
    return true;
  auto previous = phase;
  setPhase(device::Phase::Saving);
  bool saved = saveRecovery();
  setPhase(previous);
  if (!saved)
    logText("[WARN] Recovery save failed; edits remain in RAM only.\n");
  return saved;
}
void text(int x, int y, const std::string& s, uint16_t fg = INK, uint16_t bg = BG, int font = 1) {
  tft.setTextColor(fg, bg);
  tft.drawString(s.c_str(), x, y, font);
}
void button(int x, int y, int w, int h, const std::string& s, uint16_t color = PANEL) {
  tft.fillRoundRect(x + 1, y + 1, w - 2, h - 2, 3, color);
  tft.setTextColor(INK, color);
  tft.drawCentreString(s.c_str(), x + w / 2, y + (h - 8) / 2, 1);
}
void header(const std::string& name, const std::string& right = "BACK") {
  tft.fillRect(0, 0, 320, 24, PANEL);
  text(5, 7, name.substr(0, 34), INK, PANEL);
  button(270, 0, 50, 24, right, ACCENT);
}
std::vector<size_t> lineStarts() {
  std::vector<size_t> starts{0};
  for (size_t i = 0; i < editor.size(); ++i)
    if (editor[i] == '\n')
      starts.push_back(i + 1);
  return starts;
}
void keepCursor() {
  auto starts = lineStarts();
  int ln = std::upper_bound(starts.begin(), starts.end(), cursor) - starts.begin() - 1;
  if (ln < topLine)
    topLine = ln;
  if (ln >= topLine + editorRows())
    topLine = ln - editorRows() + 1;
  int col = cursor - starts[ln];
  if (col < hscroll)
    hscroll = col;
  if (col >= hscroll + 47)
    hscroll = col - 46;
}
void keyboard() {
  for (int r = 0; r < 3; ++r) {
    std::string keys = symbols ? symkeys[r] : letters[r];
    for (int c = 0; c < 10; ++c) {
      char ch = keys[c];
      if (shift && !symbols)
        ch = toupper(ch);
      button(c * 32, 120 + r * 24, 32, 24, std::string(1, ch));
    }
  }
  button(0, 192, 48, 24, symbols ? "ABC" : "123");
  button(48, 192, 48, 24, shift ? "SHIFT*" : "shift");
  button(96, 192, 128, 24, "SPACE");
  button(224, 192, 48, 24, "DEL");
  button(272, 192, 48, 24, "ENTER");
  button(0, 216, 53, 24, "LEFT");
  button(53, 216, 53, 24, "RIGHT");
  button(106, 216, 53, 24, "UP");
  button(159, 216, 53, 24, "DOWN");
  button(212, 216, 54, 24, "HOME");
  button(266, 216, 54, 24, waitingInput ? "OK" : "END");
}
std::vector<std::string> consoleLines();
void drawEditor() {
  header(waitingInput      ? "INPUT"
         : view == Console ? "COMMAND >>"
         : view == Name    ? (parameterEdit >= 0 ? "LAB PARAMETER" : "SAVE AS")
                           : (originalReadOnly ? "[RO] " + filename : filename).substr(0, 24),
         waitingInput ? "CANCEL"
         : (preview.active && view == Editor) || view == Console ||
                 (view == Name && parameterEdit >= 0)
             ? "BACK"
             : "MENU");
  if (view == Console) {
    auto lines = consoleLines();
    int start = std::max(0, int(lines.size()) - 3);
    for (int row = 0; row < 3 && start + row < int(lines.size()); ++row)
      text(4, 28 + row * 12, lines[start + row]);
    text(4, 72,
         ">> " + commandBuffer.substr(commandBuffer.size() > 46 ? commandBuffer.size() - 46 : 0) +
             "_",
         ACCENT);
    text(4, 92, "UP/DOWN: history   ENTER: execute", MUTED);
  } else if (waitingInput) {
    text(4, 32, inputPrompt.substr(0, 51), ACCENT);
    text(4, 65, inputBuffer.substr(0, 50) + "_", INK);
  } else if (view == Name) {
    text(
        5, 35,
        parameterEdit >= 0 ? Guides[parameterEdit].parameter : "File name (.m added automatically)",
        MUTED);
    text(5, 65, nameBuffer + "_", ACCENT);
    text(5, 100, status.substr(0, 35), MUTED);
    button(220, 90, 100, 27, parameterEdit >= 0 ? "APPLY" : "SAVE", ACCENT);
  } else {
    tft.fillRect(155, 0, 65, 24, PANEL);
    button(155, 0, 30, 24, editState.keyboard ? "KB-" : "KB+");
    button(185, 0, 35, 24, "EDIT");
    button(220, 0, 50, 24, running ? "STOP" : "RUN", ACCENT);
    auto starts = lineStarts();
    keepCursor();
    int curline = std::upper_bound(starts.begin(), starts.end(), cursor) - starts.begin() - 1;
    auto selected = editState.selection(cursor);
    for (int row = 0; row < editorRows(); ++row) {
      int line = topLine + row;
      if (line >= int(starts.size()))
        break;
      size_t start = starts[line], end = editor.find('\n', start);
      if (end == std::string::npos)
        end = editor.size();
      text(0, 28 + row * 12, std::to_string(line + 1), MUTED);
      if (selected.first < end && selected.second > start) {
        int a = std::max(int(selected.first > start ? selected.first - start : 0), hscroll);
        int b = std::min(int(std::min(selected.second, end) - start), hscroll + 48);
        if (b > a)
          tft.drawFastHLine(24 + (a - hscroll) * 6, 38 + row * 12, (b - a) * 6, ACCENT);
      }
      if (size_t(hscroll) < end - start)
        text(24, 28 + row * 12,
             editor.substr(start + hscroll, std::min(size_t(48), end - start - hscroll)));
      if (line == curline) {
        int x = 24 + (cursor - start - hscroll) * 6;
        tft.drawFastVLine(x, 27 + row * 12, 10, ACCENT);
      }
    }
    if (editState.keyboard) {
      if (editState.anchor < 0)
        text(4, 84, (originalReadOnly ? "Read only: EDIT > MAKE COPY" : status).substr(0, 50),
             MUTED);
      const char* quick[] = {"()", "[]", ";", "=", ".*", ":", "TPL", "IND"};
      for (int i = 0; i < 8; ++i) button(i * 40, 92, 40, 27, quick[i]);
    } else {
      text(4, 210, (originalReadOnly ? "ORIGINAL / READ ONLY" : status).substr(0, 35), MUTED);
      button(0, 220, 80, 20, "PgUp");
      button(80, 220, 80, 20, "PgDn");
      button(160, 220, 80, 20, "WORK");
      button(240, 220, 80, 20, "CONSOLE");
    }
  }
  if (waitingInput || view != Editor || editState.keyboard)
    keyboard();
}
std::vector<std::string> consoleLines() {
  std::vector<std::string> lines;
  std::string current;
  for (char ch : consoleText) {
    if (ch == '\r')
      continue;
    if (ch == '\n' || current.size() >= 51) {
      lines.push_back(current);
      current.clear();
      if (ch == '\n')
        continue;
    }
    current += ch;
  }
  if (current.size())
    lines.push_back(current);
  return lines;
}
uint16_t curveColor(size_t n, const std::string& s) {
  if (s.find('r') != s.npos)
    return TFT_RED;
  if (s.find('g') != s.npos)
    return TFT_GREEN;
  if (s.find('b') != s.npos)
    return TFT_BLUE;
  if (s.find('c') != s.npos)
    return TFT_CYAN;
  if (s.find('m') != s.npos)
    return TFT_MAGENTA;
  if (s.find('y') != s.npos)
    return TFT_YELLOW;
  if (s.find('w') != s.npos)
    return TFT_WHITE;
  uint16_t c[] = {TFT_CYAN,   TFT_YELLOW, TFT_MAGENTA, TFT_GREEN,
                  TFT_ORANGE, TFT_RED,    TFT_WHITE,   TFT_BLUE};
  return c[n % 8];
}
const mm::PlotPanel& measurementPanel() {
  auto it = engine.plot.panels.find(plotTools.panel);
  return it == engine.plot.panels.end() ? static_cast<const mm::PlotPanel&>(engine.plot)
                                        : it->second;
}
void drawPlotArea(const mm::PlotPanel& p, int width, int height) {
  double xmin = INFINITY, xmax = -INFINITY, ymin = INFINITY, ymax = -INFINITY;
  bool stem = false;
  for (auto& c : p.curves) {
    stem |= c.stem;
    for (size_t i = 0; i < c.x.size(); ++i)
      if (std::isfinite(c.x[i]) && std::isfinite(c.y[i])) {
        xmin = std::min(xmin, double(c.x[i]));
        xmax = std::max(xmax, double(c.x[i]));
        ymin = std::min(ymin, double(c.y[i]));
        ymax = std::max(ymax, double(c.y[i]));
      }
  }
  if (!std::isfinite(xmin)) {
    text(50, 100, "No finite plot data");
    return;
  }
  if (stem) {
    ymin = std::min(ymin, 0.0);
    ymax = std::max(ymax, 0.0);
  }
  device::expandPlotRange(xmin, xmax);
  device::expandPlotRange(ymin, ymax);
  double pad = (ymax - ymin) * 0.06;
  ymin -= pad;
  ymax += pad;
  if (p.manual) {
    xmin = p.xmin;
    xmax = p.xmax;
    ymin = p.ymin;
    ymax = p.ymax;
  }
  if (plotTools.enabled) {
    if (plotTools.manual) {
      xmin = plotTools.bounds.xmin;
      xmax = plotTools.bounds.xmax;
      ymin = plotTools.bounds.ymin;
      ymax = plotTools.bounds.ymax;
    } else
      plotTools.bounds = {xmin, xmax, ymin, ymax};
  }
  const int left = width < 220 ? 30 : 42, right = width - 12, top = 23, bottom = height - 38;
  auto px = [&](double x) { return left + (x - xmin) / (xmax - xmin) * (right - left); };
  auto py = [&](double y) { return bottom - (y - ymin) / (ymax - ymin) * (bottom - top); };
  if (p.grid) {
    for (int i = 0; i <= 5; ++i) {
      int x = left + i * (right - left) / 5, y = top + i * (bottom - top) / 5;
      tft.drawFastVLine(x, top, bottom - top, GRID);
      tft.drawFastHLine(left, y, right - left, GRID);
    }
  }
  tft.drawRect(left, top, right - left + 1, bottom - top + 1, MUTED);
  if (ymin <= 0 && ymax >= 0)
    tft.drawFastHLine(left, py(0), right - left, MUTED);
  if (xmin <= 0 && xmax >= 0)
    tft.drawFastVLine(px(0), top, bottom - top, MUTED);
  char b[32];
  for (int k = 0; k <= 4; ++k) {
    double x = xmin + (xmax - xmin) * k / 4, y = ymin + (ymax - ymin) * k / 4;
    snprintf(b, sizeof b, "%.3g", double(x));
    text(std::max(0, int(px(x)) - 12), bottom + 3, b, MUTED);
    snprintf(b, sizeof b, "%.3g", double(y));
    text(0, py(y) - 3, b, MUTED);
  }
  for (size_t n = 0; n < p.curves.size(); ++n) {
    auto& c = p.curves[n];
    uint16_t color = curveColor(n, c.style);
    bool marker =
        c.style.find('o') != c.style.npos || c.style.find('*') != c.style.npos || c.style == ".";
    for (size_t i = 0; i < c.x.size(); ++i) {
      if (!std::isfinite(c.x[i]) || !std::isfinite(c.y[i]))
        continue;
      double x0 = c.x[i], y0 = c.y[i], x1 = x0, y1 = c.stem ? 0 : y0;
      bool line = c.stem;
      if (!c.stem && i > 0 && std::isfinite(c.x[i - 1]) && std::isfinite(c.y[i - 1])) {
        x1 = c.x[i - 1];
        y1 = c.y[i - 1];
        line = c.style != ".";
      }
      if (line && device::clipLine(x0, y0, x1, y1, xmin, xmax, ymin, ymax))
        tft.drawLine(px(x0), py(y0), px(x1), py(y1), color);
      if ((marker || c.stem) && c.x[i] >= xmin && c.x[i] <= xmax && c.y[i] >= ymin &&
          c.y[i] <= ymax)
        tft.fillCircle(px(c.x[i]), py(c.y[i]), 2, color);
    }
  }
  if (plotTools.enabled)
    for (int i = 0; i < 2; ++i)
      if (plotTools.selected[i]) {
        double x = plotTools.x[i], y = plotTools.y[i];
        if (x >= xmin && x <= xmax && y >= ymin && y <= ymax) {
          uint16_t color = i == 0 ? TFT_YELLOW : TFT_MAGENTA;
          tft.drawFastVLine(px(x), top, bottom - top, color);
          tft.drawFastHLine(left, py(y), right - left, color);
          tft.fillCircle(px(x), py(y), 3, color);
        }
      }
  text(4, 4, p.title.substr(0, (width - 8) / 6), ACCENT);
  text(left, height - 11, p.xlabel.substr(0, (width - left) / 6), MUTED);
  text(0, height - 23, p.ylabel.substr(0, width / 12), MUTED);
  for (size_t k = 0; k < p.legend.size() && k < p.curves.size(); ++k) {
    int y = top + 3 + k * 10;
    if (y + 8 >= bottom)
      break;
    std::string label = p.legend[k].substr(0, width < 220 ? 10 : 20);
    int x = right - int(label.size()) * 6 - 12;
    tft.fillRect(x, y, 12 + label.size() * 6, 9, BG);
    tft.drawFastHLine(x, y + 4, 9, curveColor(k, p.curves[k].style));
    text(x + 12, y, label);
  }
}
void drawPlot() {
  auto& plot = engine.plot;
  if (plotTools.enabled) {
    tft.setViewport(0, 24, 320, 142);
    drawPlotArea(measurementPanel(), 320, 142);
    tft.resetViewport();
    char line[96];
    int c = plotTools.cursor;
    if (plotTools.selected[c])
      snprintf(line, sizeof line, "%c: x=%.5g y=%.5g", 'A' + c, plotTools.x[c], plotTools.y[c]);
    else
      snprintf(line, sizeof line, "Tap graph to snap cursor %c to sample", 'A' + c);
    text(4, 167, line, ACCENT);
    if (plotTools.selected[0] && plotTools.selected[1]) {
      snprintf(line, sizeof line, "dx=%.5g dy=%.5g", plotTools.x[1] - plotTools.x[0],
               plotTools.y[1] - plotTools.y[0]);
      text(4, 179, line, MUTED);
    }
    button(0, 192, 40, 24, c == 0 ? "A*" : "A");
    button(40, 192, 40, 24, c == 1 ? "B*" : "B");
    button(80, 192, 50, 24, "ZOOM+");
    button(130, 192, 50, 24, "ZOOM-");
    button(180, 192, 70, 24, "RESET");
    button(250, 192, 70, 24, "PANEL");
    button(0, 216, 80, 24, "LEFT");
    button(80, 216, 80, 24, "RIGHT");
    button(160, 216, 80, 24, "UP");
    button(240, 216, 80, 24, "DOWN");
    return;
  }
  auto panel = [&](const mm::PlotPanel& p) {
    if (p.curves.empty())
      return;
    int x = p.col0 * 320 / plot.panelCols, y = 24 + p.row0 * 216 / plot.panelRows;
    int w = (p.col1 - p.col0 + 1) * 320 / plot.panelCols,
        h = (p.row1 - p.row0 + 1) * 216 / plot.panelRows;
    tft.setViewport(x, y, w, h);
    drawPlotArea(p, w, h);
    tft.resetViewport();
  };
  for (const auto& item : plot.panels) panel(item.second);
  panel(plot);
}
void listFiles() {
  files.clear();
  if (fsReady) {
    File root = LittleFS.open("/");
    File f = root.openNextFile();
    while (f) {
      std::string n = f.name();
      if (n.size() > 2 && n.substr(n.size() - 2) == ".m" && n != "autosave.m")
        files.push_back(n);
      f = root.openNextFile();
    }
  }
  std::sort(files.begin(), files.end());
  filePage = 0;
}
void draw() {
  tft.fillScreen(BG);
  if (view == Editor || view == Name || view == Console) {
    drawEditor();
    return;
  }
  if (view == Result) {
    header(showConsole ? "CONSOLE" : "PLOT");
    button(205, 0, 65, 24, showConsole ? "PLOT" : "TEXT");
    if (!showConsole)
      button(135, 0, 70, 24, plotTools.enabled ? "OVERVIEW" : "MEASURE");
    if (!showConsole && engine.plot.hasData())
      drawPlot();
    else {
      auto lines = consoleLines();
      int start = std::max(0, int(lines.size()) - 17 - consoleScroll);
      for (int i = 0; i < 17 && start + i < int(lines.size()); ++i)
        text(4, 29 + i * 11, lines[start + i]);
      button(0, 216, 70, 24, "COMMAND");
      button(70, 216, 70, 24, "VARS");
      if (errorNavigable)
        button(140, 216, 80, 24, "GO ERROR");
      button(220, 216, 50, 24, "UP");
      button(270, 216, 50, 24, "DOWN");
    }
    return;
  }
  if (view == Menu) {
    header("MINIMAT / MENU");
    const char* names[] = {"Save",
                           "Save as...",
                           "Load .m file",
                           "Pre-burned labs (10)",
                           "Editor tools / Clear",
                           "Display / touch / brightness",
                           "Workspace / console"};
    for (int i = 0; i < 7; ++i) button(10, 28 + i * 27, 300, 26, names[i]);
    return;
  }
  if (view == Files || view == Labs) {
    header(view == Labs ? "PRE-BURNED LABS" : "LOAD SCRIPT");
    int count = view == Labs ? LAB_COUNT : files.size();
    for (int row = 0; row < 7; ++row) {
      int i = filePage * 7 + row;
      if (i >= count)
        break;
      button(6, 28 + row * 25, 308, 24, view == Labs ? LABS[i].name : files[i]);
    }
    button(0, 212, 80, 28, "PREV");
    button(240, 212, 80, 28, "NEXT");
    text(100, 222, "Page " + std::to_string(filePage + 1));
    return;
  }
  if (view == EditTools) {
    header("EDITOR TOOLS");
    const char* labels[] = {"UNDO",      "REDO",  "SELECT",    "COPY",        "CUT",     "PASTE",
                            "TEMPLATES", "CLEAR", "MAKE COPY", "CLEAR & RUN", "CONSOLE", "HELP"};
    for (int i = 0; i < 12; ++i) button((i % 2) * 160, 28 + (i / 2) * 29, 160, 28, labels[i]);
    text(4, 211,
         editState.anchor < 0 ? "Select, move cursor, then copy/cut."
                              : "Selection active; move cursor.",
         MUTED);
    button(0, 222, 320, 18, editState.indent ? "Auto indentation: ON" : "Auto indentation: OFF");
    return;
  }
  if (view == Templates) {
    header("INSERT TEMPLATE");
    const char* labels[] = {"plot(x,y);",
                            "for k=1:10 ... end",
                            "if condition ... else ... end",
                            "while condition ... end",
                            "zeros(rows,cols)",
                            "linspace(start,end,count)",
                            "function y=f(x) ... end"};
    for (int i = 0; i < 7; ++i) button(10, 28 + i * 29, 300, 28, labels[i]);
    return;
  }
  if (view == Workspace) {
    header("WORKSPACE");
    int i = 0;
    for (const auto& kv : engine.vars) {
      if (i >= workspacePage * 6 && i < workspacePage * 6 + 6) {
        const auto& v = kv.second;
        std::string type =
            v.symbolic                ? "sym"
            : v.transfer              ? "tf"
            : !v.functionBody.empty() ? "fn"
            : v.text                  ? "char"
            : v.logical
                ? "logical"
                : (std::any_of(v.d.begin(), v.d.end(), [](mm::C z) { return z.imag() != 0; })
                       ? "complex"
                       : "real");
        button(4, 28 + (i % 6) * 27, 312, 26,
               kv.first.substr(0, 18) + " " + std::to_string(v.rows) + "x" +
                   std::to_string(v.cols) + " " + type + " " +
                   std::to_string(v.size() * sizeof(mm::C)) + "B");
      }
      ++i;
    }
    if (engine.vars.empty())
      text(8, 50, "Workspace empty. Run a script first.", MUTED);
    button(0, 194, 80, 23, "PREV");
    button(80, 194, 80, 23, "NEXT");
    button(160, 194, 160, 23, "COMMAND >>");
    text(5, 224,
         "Page " + std::to_string(workspacePage + 1) + " / " +
             std::to_string(std::max(1, (i + 5) / 6)) + "; tap variable to inspect",
         MUTED);
    return;
  }
  if (view == Matrix) {
    header(matrixName);
    auto it = engine.vars.find(matrixName);
    if (it == engine.vars.end()) {
      text(8, 50, "Variable no longer exists");
      return;
    }
    const auto& value = it->second;
    text(4, 28,
         std::to_string(value.rows) + " rows x " + std::to_string(value.cols) + " columns; " +
             std::to_string(value.size() * sizeof(mm::C)) + " data bytes",
         MUTED);
    if (value.symbolic || value.transfer || !value.functionBody.empty() || value.text) {
      std::string formatted;
      try {
        formatted = mm::format(value);
      } catch (const std::exception& error) {
        formatted = std::string("Cannot display: ") + error.what();
      }
      for (int row = 0; row < 13 && size_t(row * 50) < formatted.size(); ++row)
        text(4, 48 + row * 11, formatted.substr(row * 50, 50));
    } else {
      for (int c = 0; c < 2 && matrixCol + c < value.cols; ++c)
        text(36 + c * 142, 46, "col " + std::to_string(matrixCol + c + 1), ACCENT);
      for (int r = 0; r < 9 && matrixRow + r < value.rows; ++r) {
        text(0, 64 + r * 15, std::to_string(matrixRow + r + 1), MUTED);
        for (int c = 0; c < 2 && matrixCol + c < value.cols; ++c)
          text(36 + c * 142, 64 + r * 15,
               mm::format(mm::Value(value.at(matrixRow + r, matrixCol + c))).substr(0, 22));
      }
    }
    button(0, 216, 64, 24, "ROW-");
    button(64, 216, 64, 24, "ROW+");
    button(128, 216, 64, 24, "COL-");
    button(192, 216, 64, 24, "COL+");
    button(256, 216, 64, 24, "VARS");
    return;
  }
  if (view == Guide) {
    const auto& guide = Guides[guideIndex];
    header("LAB " + std::to_string(guideIndex + 1) + " / " + guide.title);
    text(5, 30, "OBJECTIVE", ACCENT);
    text(5, 44, guide.objective);
    text(5, 65, "EXPECTED / AUTOMATIC CHECK", ACCENT);
    text(5, 79, guide.expected);
    text(5, 99, "Adapted experiment; see original source.", MUTED);
    button(5, 116, 310, 29, std::string(guide.parameter) + ": " + guideValues[guideIndex]);
    button(5, 150, 150, 29, "RUN GUIDED");
    button(165, 150, 150, 29, "EDIT COPY");
    button(5, 184, 310, 27, "VIEW ORIGINAL (READ ONLY)");
    text(5, 224, "Checks report [OK] or a diagnostic.", MUTED);
    return;
  }
  if (view == Settings) {
    header("DISPLAY / TOUCH");
    button(10, 28, 300, 25, "Rotate screen 180 degrees");
    button(10, 56, 300, 25, "Calibrate touch");
    button(10, 84, 300, 25, "Reset touch to static profile");
    button(10, 112, 300, 25,
           deviceSettings.inverted ? "Screen inversion: ON" : "Screen inversion: OFF");
    button(10, 140, 300, 25,
           deviceSettings.lightTheme ? "Screen colours: LIGHT" : "Screen colours: DARK");
    const auto& light = deviceSettings.brightness;
    button(10, 168, 145, 25,
           light.automatic ? (light.ldrPin < 0 ? "Auto: WAIT PIN" : "Auto: ON") : "Auto: OFF");
    button(165, 168, 145, 25, light.darkAdc > light.brightAdc ? "LDR: INVERSE" : "LDR: NORMAL");
    button(10, 196, 145, 22, "Brightness -");
    button(165, 196, 145, 22, "Brightness +");
    text(5, 225, status.substr(0, 51), ACCENT);
    return;
  }
  if (view == Calibrate) {
    header("TOUCH CALIBRATION");
    text(12, 80, "Tap each cross with stylus", ACCENT);
    text(12, 96, "Calibration is saved to NVS", MUTED);
    int xs[] = {20, 300, 300, 20}, ys[] = {40, 40, 220, 220};
    int x = xs[calStep], y = ys[calStep];
    tft.drawCircle(x, y, 9, INK);
    tft.drawFastHLine(x - 13, y, 27, ACCENT);
    tft.drawFastVLine(x, y - 13, 27, ACCENT);
    return;
  }
  if (view == Help) {
    header("HELP / MINIMAT");
    const char* h[] = {"KB-/KB+: keyboard / reading mode.",
                       "EDIT: undo/redo, select, copy/paste.",
                       "EDIT > Clear & Run: fresh workspace.",
                       "WORKSPACE: tap a variable to inspect.",
                       "COMMAND >>: UP/DOWN recalls history.",
                       "PLOT > MEASURE: A/B cursors and zoom.",
                       "PANEL enlarges a single subplot.",
                       "LABS: parameters, checks, originals.",
                       "GO ERROR: jump to source location.",
                       "Originals: MAKE COPY before editing.",
                       "USB Serial: 115200 baud",
                       "LOAD name / SAVE name / RUN / LIST",
                       "PUT name then source, then .END",
                       "STOP / Ctrl-C: cancel execution",
                       "INPUT always opens the keyboard.",
                       "Limits: 2048 cells/array; script 16KB."};
    for (int i = 0; i < 16; ++i) text(5, 29 + i * 12, h[i], i == 4 ? ACCENT : INK);
  }
}
void changed() {
  dirty = true;
  setPhase(device::Phase::Editing);
  editedAt = millis();
  status = "Edited";
}
void insertText(const std::string& s) {
  bool script = !waitingInput && view != Name && view != Console;
  if (script && originalReadOnly) {
    status = "Original is read only; MAKE COPY";
    return;
  }
  std::string& target = waitingInput      ? inputBuffer
                        : view == Name    ? nameBuffer
                        : view == Console ? commandBuffer
                                          : editor;
  size_t pos = script ? cursor : target.size();
  auto selected = script ? editState.selection(cursor) : std::make_pair(pos, pos);
  if (target.size() - (selected.second - selected.first) + s.size() >
      (view == Console ? 512u : mm::MAX_SCRIPT)) {
    status = "Text size limit";
    return;
  }
  if (script)
    editState.record(editor, cursor);
  target.replace(selected.first, selected.second - selected.first, s);
  if (script) {
    cursor = selected.first + s.size();
    editState.anchor = -1;
    changed();
  }
}
void loadScript(const std::string& name, const std::string& source, bool readOnly = false) {
  std::string safeSource = source;
  restorePreview();
  editor = std::move(safeSource);
  originalReadOnly = readOnly;
  prefs.putBool("readonly", readOnly);
  editState.reset();
  errorNavigable = false;
  filename = name;
  cursor = 0;
  topLine = hscroll = 0;
  dirty = false;
  status = "Loaded " + name;
  view = Editor;
  setPhase(device::Phase::Ready);
  if (!saveRecovery()) {
    status = "Loaded; recovery save failed";
    setPhase(device::Phase::Error);
  }
  draw();
}
void saveCurrent() {
  if (originalReadOnly || preview.active) {
    status = "Original is read only; MAKE COPY";
    return;
  }
  setPhase(device::Phase::Saving);
  if (!writeText(filename, editor)) {
    status = "Save failed (filesystem)";
    setPhase(device::Phase::Error);
    return;
  }
  if (saveRecovery()) {
    status = "Saved " + filename;
    dirty = false;
    setPhase(device::Phase::Success);
  } else {
    status = "Saved; recovery write failed";
    dirty = true;
    editedAt = millis();
    setPhase(device::Phase::Error);
  }
}
void moveVertical(int delta) {
  auto starts = lineStarts();
  int line = std::upper_bound(starts.begin(), starts.end(), cursor) - starts.begin() - 1;
  size_t col = cursor - starts[line];
  int next = constrain(line + delta, 0, int(starts.size()) - 1);
  size_t end = next + 1 < int(starts.size()) ? starts[next + 1] - 1 : editor.size();
  cursor = starts[next] + std::min(col, end - starts[next]);
}
void tap(int x, int y) {
  if (x < 0 || x >= 320 || y < 0 || y >= 240)
    return;
  if (running && !waitingInput) {
    if (x >= 270 && y < 24)
      cancelRun = true;
    return;
  }
  if (waitingInput || view == Editor || view == Name || view == Console) {
    if (y < 24) {
      if (waitingInput) {
        if (x >= 270) {
          waitingInput = false;
          cancelRun = true;
        }
        return;
      }
      if (x >= 270) {
        if (view == Console) {
          view = Result;
          draw();
          return;
        }
        if (view == Editor && preview.active) {
          restorePreview();
          draw();
          return;
        }
        if (view == Name && parameterEdit >= 0) {
          parameterEdit = -1;
          view = Guide;
          draw();
          return;
        }
        view = Menu;
        draw();
        return;
      }
      if (view == Editor && x >= 155 && x < 220) {
        if (x < 185) {
          editState.keyboard = !editState.keyboard;
          prefs.putBool("keyboard", editState.keyboard);
        } else
          view = EditTools;
        draw();
        return;
      }
      if (view == Editor && x >= 220) {
        runScript();
        return;
      }
    }
    if (!waitingInput && view == Editor && !editState.keyboard && y >= 220) {
      if (x < 80)
        moveVertical(-editorRows());
      else if (x < 160)
        moveVertical(editorRows());
      else if (x < 240) {
        workspacePage = 0;
        view = Workspace;
      } else
        view = Console;
      draw();
      return;
    }
    if (!waitingInput && view == Editor && editState.keyboard && y >= 92 && y < 120) {
      int key = x / 40;
      if (key == 6)
        view = Templates;
      else if (key == 7)
        insertText("  ");
      else {
        const char* quick[] = {"()", "[]", ";", "=", ".*", ":"};
        insertText(quick[key]);
        if (key < 2 && !originalReadOnly)
          --cursor;
      }
      draw();
      return;
    }
    if (view == Name && y >= 90 && y < 120 && x >= 220) {
      if (parameterEdit >= 0) {
        try {
          mm::Engine evaluator;
          evaluator.guard = engine.guard;
          double value = evaluator.eval(nameBuffer).real();
          const auto& guide = Guides[parameterEdit];
          if (!std::isfinite(value) || value < guide.minimum || value > guide.maximum ||
              (parameterEdit == 6 && std::floor(value) != value))
            throw mm::Error("Value outside allowed range");
          char numeric[32];
          snprintf(numeric, sizeof numeric, "%.9g", value);
          guideValues[parameterEdit] = numeric;
          prefs.putString(("guide" + std::to_string(parameterEdit)).c_str(), numeric);
          parameterEdit = -1;
          view = Guide;
          status = "Parameter updated";
        } catch (const std::exception& error) {
          status = error.what();
        }
        draw();
        return;
      }
      std::string n = scriptName(nameBuffer);
      if (validName(n)) {
        filename = n;
        saveCurrent();
        view = Editor;
      } else {
        status = "Use letters, numbers, _, -";
        setPhase(device::Phase::Error);
      }
      draw();
      return;
    }
    if ((waitingInput || view != Editor || editState.keyboard) && y >= 120 && y < 192) {
      int row = (y - 120) / 24, col = x / 32;
      std::string k = symbols ? symkeys[row] : letters[row];
      char c = k[col];
      if (shift && !symbols)
        c = toupper(c);
      insertText(std::string(1, c));
    } else if ((waitingInput || view != Editor || editState.keyboard) && y >= 192 && y < 216) {
      if (x < 48)
        symbols = !symbols;
      else if (x < 96)
        shift = !shift;
      else if (x < 224)
        insertText(" ");
      else if (x < 272) {
        auto& v = waitingInput      ? inputBuffer
                  : view == Name    ? nameBuffer
                  : view == Console ? commandBuffer
                                    : editor;
        if (waitingInput || view == Name || view == Console) {
          if (v.size())
            v.pop_back();
        } else if (!originalReadOnly) {
          auto selected = editState.selection(cursor);
          if (selected.first != selected.second)
            insertText("");
          else if (cursor) {
            editState.record(editor, cursor);
            v.erase(--cursor, 1);
            changed();
          }
        }
      } else {
        if (waitingInput)
          waitingInput = false;
        else if (view == Name) {
          tap(230, 100);
          return;
        } else if (view == Console) {
          executeConsole();
          return;
        } else
          insertText(editState.newline(editor, cursor));
      }
    } else if (y >= 216) {
      if (waitingInput) {
        if (x >= 266)
          waitingInput = false;
      } else if (view == Console) {
        if (x >= 106 && x < 212)
          commandBuffer = commandHistory.move(x < 159 ? -1 : 1, commandBuffer);
        else if (x >= 266) {
          executeConsole();
          return;
        }
      } else if (view == Editor) {
        if (x < 53 && cursor)
          --cursor;
        else if (x >= 53 && x < 106 && cursor < editor.size())
          ++cursor;
        else if (x >= 106 && x < 159)
          moveVertical(-1);
        else if (x >= 159 && x < 212)
          moveVertical(1);
        else if (x >= 212 && x < 266) {
          size_t p = cursor ? editor.rfind('\n', cursor - 1) : std::string::npos;
          cursor = p == std::string::npos ? 0 : p + 1;
        } else if (x >= 266) {
          size_t p = editor.find('\n', cursor);
          cursor = p == std::string::npos ? editor.size() : p;
        }
      }
    } else if (!waitingInput && view == Editor && editState.keyboard && y >= 100) {
      if (x >= 270)
        moveVertical(6);
      else if (x >= 222)
        moveVertical(-6);
    } else if (!waitingInput && view == Editor && y >= 27 && y < (editState.keyboard ? 88 : 208)) {
      auto starts = lineStarts();
      int line = topLine + (y - 27) / 12;
      if (line < int(starts.size())) {
        size_t end = line + 1 < int(starts.size()) ? starts[line + 1] - 1 : editor.size();
        cursor = std::min(end, starts[line] + hscroll + std::max(0, (x - 24) / 6));
      }
    }
    draw();
    return;
  }
  if (x >= 270 && y < 24) {
    view = view == Matrix ? Workspace : view == Guide ? Labs : Editor;
    draw();
    return;
  }
  if (view == Result) {
    if (!showConsole && y < 24 && x >= 135 && x < 205) {
      plotTools.enabled = !plotTools.enabled;
      plotTools.panel = engine.plot.active;
      plotTools.reset();
      draw();
      return;
    }
    if (!showConsole && plotTools.enabled && y >= 24) {
      if (y >= 216)
        plotTools.pan(x < 80 ? -1 : x < 160 ? 1 : 0, x >= 160 ? (x < 240 ? 1 : -1) : 0);
      else if (y >= 192) {
        if (x < 80)
          plotTools.cursor = x / 40;
        else if (x < 130)
          plotTools.zoom(.5);
        else if (x < 180)
          plotTools.zoom(2);
        else if (x < 250)
          plotTools.reset();
        else {
          std::vector<int> keys{engine.plot.active};
          for (const auto& item : engine.plot.panels) keys.push_back(item.first);
          auto it = std::find(keys.begin(), keys.end(), plotTools.panel);
          plotTools.panel =
              keys[(it == keys.end() ? 0 : size_t(it - keys.begin() + 1)) % keys.size()];
          plotTools.reset();
        }
      } else if (x >= 42 && x <= 308 && y >= 47 && y <= 128) {
        const auto& panel = measurementPanel();
        const auto& bounds = plotTools.bounds;
        double distance = INFINITY;
        for (const auto& curve : panel.curves)
          for (size_t i = 0; i < curve.x.size(); ++i) {
            double cx = curve.x[i], cy = curve.y[i];
            if (!std::isfinite(cx) || !std::isfinite(cy) || cx < bounds.xmin || cx > bounds.xmax ||
                cy < bounds.ymin || cy > bounds.ymax)
              continue;
            double px = 42 + (cx - bounds.xmin) / (bounds.xmax - bounds.xmin) * 266;
            double py = 128 - (cy - bounds.ymin) / (bounds.ymax - bounds.ymin) * 81;
            double d = (px - x) * (px - x) + (py - y) * (py - y);
            if (d < distance) {
              distance = d;
              plotTools.x[plotTools.cursor] = cx;
              plotTools.y[plotTools.cursor] = cy;
              plotTools.selected[plotTools.cursor] = true;
            }
          }
      }
      draw();
      return;
    }
    if (y < 24 && x >= 205) {
      showConsole = !showConsole;
      consoleScroll = 0;
    } else if (showConsole && y >= 216 && x < 220) {
      if (x < 70)
        view = Console;
      else if (x < 140) {
        workspacePage = 0;
        view = Workspace;
      } else if (errorNavigable) {
        goToError();
        return;
      }
    } else if (y >= 216 && x >= 220) {
      if (x < 270)
        consoleScroll = std::min(consoleScroll + 10, std::max(0, int(consoleLines().size()) - 17));
      else
        consoleScroll = std::max(0, consoleScroll - 10);
    }
    draw();
    return;
  }
  if (view == Menu && y >= 28 && y < 217) {
    int item = (y - 28) / 27;
    switch (item) {
      case 0:
        saveCurrent();
        view = Editor;
        break;
      case 1:
        parameterEdit = -1;
        if (originalReadOnly) {
          status = "Use MAKE COPY first";
          view = EditTools;
          break;
        }
        nameBuffer = filename;
        view = Name;
        break;
      case 2:
        listFiles();
        view = Files;
        break;
      case 3:
        filePage = 0;
        view = Labs;
        break;
      case 4:
        view = EditTools;
        break;
      case 5:
        view = Settings;
        break;
      case 6:
        workspacePage = 0;
        view = Workspace;
        break;
    }
    draw();
    return;
  }
  if (view == EditTools) {
    if (y >= 222) {
      editState.indent = !editState.indent;
      prefs.putBool("indent", editState.indent);
    } else if (y >= 28 && y < 202) {
      int item = ((y - 28) / 29) * 2 + x / 160;
      auto selected = editState.selection(cursor);
      if (item == 0 || item == 1) {
        if (!originalReadOnly && editState.restore(editor, cursor, item == 1))
          changed();
        view = Editor;
      } else if (item == 2) {
        editState.anchor = int(cursor);
        status = "Move cursor to extend selection";
        view = Editor;
      } else if (item == 3 || item == 4) {
        editState.clipboard = editor.substr(selected.first, selected.second - selected.first);
        view = Editor;
        if (item == 4)
          insertText("");
        else
          editState.anchor = -1;
      } else if (item == 5) {
        view = Editor;
        insertText(editState.clipboard);
      } else if (item == 6)
        view = Templates;
      else if (item == 7) {
        view = Editor;
        if (!originalReadOnly) {
          editState.record(editor, cursor);
          editor.clear();
          cursor = 0;
          editState.anchor = -1;
          changed();
        }
      } else if (item == 8) {
        std::string copy = "my_" + filename;
        if (copy.size() > 40)
          copy = "my_script.m";
        loadScript(copy, editor);
        changed();
      } else if (item == 9) {
        view = Editor;
        runScript(true);
        return;
      } else if (item == 10)
        view = Console;
      else if (item == 11)
        view = Help;
    }
    draw();
    return;
  }
  if (view == Templates) {
    if (y >= 28 && y < 231) {
      const char* templates[] = {"plot(x,y); grid on;\n",
                                 "for k=1:10\n  \nend\n",
                                 "if condition\n  \nelse\n  \nend\n",
                                 "while condition\n  \nend\n",
                                 "zeros(2,2)",
                                 "linspace(0,1,100)",
                                 "function y=f(x)\n  y=x;\nend\n"};
      view = Editor;
      insertText(templates[(y - 28) / 29]);
    }
    draw();
    return;
  }
  if (view == Workspace) {
    if (y >= 194 && y < 217) {
      if (x < 80)
        workspacePage = std::max(0, workspacePage - 1);
      else if (x < 160)
        workspacePage = std::min(std::max(0, (int(engine.vars.size()) - 1) / 6), workspacePage + 1);
      else
        view = Console;
    } else if (y >= 28 && y < 190) {
      int index = workspacePage * 6 + (y - 28) / 27;
      if (index < int(engine.vars.size())) {
        auto it = engine.vars.begin();
        std::advance(it, index);
        matrixName = it->first;
        matrixRow = matrixCol = 0;
        view = Matrix;
      }
    }
    draw();
    return;
  }
  if (view == Matrix) {
    if (y >= 216) {
      auto it = engine.vars.find(matrixName);
      if (x >= 256)
        view = Workspace;
      else if (it != engine.vars.end()) {
        if (x < 64)
          matrixRow = std::max(0, matrixRow - 9);
        else if (x < 128)
          matrixRow = std::min(std::max(0, it->second.rows - 1), matrixRow + 9);
        else if (x < 192)
          matrixCol = std::max(0, matrixCol - 2);
        else
          matrixCol = std::min(std::max(0, it->second.cols - 1), matrixCol + 2);
      }
    }
    draw();
    return;
  }
  if (view == Guide) {
    if (y >= 116 && y < 145) {
      parameterEdit = guideIndex;
      nameBuffer = guideValues[guideIndex];
      view = Name;
      status = "Allowed: " + std::to_string(Guides[guideIndex].minimum) + ".." +
               std::to_string(Guides[guideIndex].maximum);
    } else if (y >= 150 && y < 179) {
      const auto& guide = Guides[guideIndex];
      std::string source = std::string("% Guided lab ") + std::to_string(guideIndex + 1) + "\n" +
                           guide.before + guideValues[guideIndex] + guide.after +
                           "\ndisp('Guided checks passed');\n";
      loadScript("my_" + std::string(LABS[guideIndex].name), source);
      changed();
      if (x < 160) {
        runScript(true);
        return;
      }
    } else if (y >= 184 && y < 211) {
      loadScript(LABS[guideIndex].name, LABS[guideIndex].source, true);
      status = "Original read only / EDIT > MAKE COPY";
    }
    draw();
    return;
  }
  if (view == Settings) {
    auto next = deviceSettings;
    if (y >= 28 && y < 53) {
      next.screenRotation = next.screenRotation == 1 ? 3 : 1;
      saveDeviceSettings(next);
    } else if (y >= 56 && y < 81) {
      calStep = 0;
      view = Calibrate;
    } else if (y >= 84 && y < 109) {
      next.calibration = config::TouchCalibration;
      saveDeviceSettings(next);
    } else if (y >= 112 && y < 137) {
      next.inverted = !next.inverted;
      saveDeviceSettings(next);
    } else if (y >= 140 && y < 165) {
      next.lightTheme = !next.lightTheme;
      saveDeviceSettings(next);
    } else if (y >= 168 && y < 193) {
      if (x < 160)
        next.brightness.automatic = !next.brightness.automatic;
      else
        std::swap(next.brightness.darkAdc, next.brightness.brightAdc);
      if (saveDeviceSettings(next) && next.brightness.automatic && next.brightness.ldrPin < 0)
        status = "Auto saved; waiting for LDR pin";
    } else if (y >= 196 && y < 218) {
      next.brightness.automatic = false;
      next.brightness.manualDuty = std::clamp(next.brightness.manualDuty + (x < 160 ? -20 : 20),
                                              next.brightness.minDuty, next.brightness.maxDuty);
      saveDeviceSettings(next);
    }
    draw();
    return;
  }
  if (view == Files || view == Labs) {
    int count = view == Labs ? LAB_COUNT : files.size();
    if (y >= 212) {
      if (x < 80)
        filePage = std::max(0, filePage - 1);
      else if (x >= 240 && filePage * 7 + 7 < count)
        ++filePage;
      draw();
      return;
    }
    if (y >= 28 && y < 203) {
      int i = filePage * 7 + (y - 28) / 25;
      if (i < count) {
        if (view == Labs) {
          guideIndex = i;
          view = Guide;
          draw();
        } else {
          std::string n = files[i];
          loadScript(n, readText(n));
        }
      }
    }
    return;
  }
}
// TFT_eSPI leaves HSPI in transmit-only mode. XPT2046 uses Arduino SPI transfers,
// which assume full duplex and do not restore these bits in beginTransaction().
void prepareTouch() {
  digitalWrite(TFT_CS, HIGH);
  SET_PERI_REG_MASK(SPI_USER_REG(HSPI), SPI_USR_MOSI | SPI_USR_MISO | SPI_DOUTDIN);
}
void handleRawTouch(int rawX, int rawY, int pressure) {
  if (pressure < 400 || pressure > 8190 || rawX < 0 || rawX > 4095 || rawY < 0 || rawY > 4095)
    return;
  device::Point point;
  if (!device::mapTouch(deviceSettings.calibration, deviceSettings.screenRotation, rawX, rawY,
                        point))
    return;
  if (view == Calibrate) {
    if (point.x >= 270 && point.y < 24) {
      view = Settings;
      draw();
      return;
    }
    calSamples[calStep++] = {rawX, rawY};
    if (calStep == 4) {
      device::Calibration candidate;
      if (device::fitCalibration(calSamples, deviceSettings.screenRotation, candidate)) {
        auto next = deviceSettings;
        next.calibration = candidate;
        if (saveDeviceSettings(next))
          status = "Touch calibration saved";
      } else {
        status = "Calibration rejected: retry";
        setPhase(device::Phase::Error);
      }
      view = Settings;
    }
    draw();
    return;
  }
  tap(point.x, point.y);
}
void pollTouch() {
  if (digitalRead(36) == LOW)
    prepareTouch();
  bool down = digitalRead(36) == LOW && touch.touched();
  if (!touchPress.ready(down, millis()))
    return;
  // Get a fresh sample after the 50 ms settling window, never the first point.
  prepareTouch();
  TS_Point p = touch.getPoint();
  if (p.z < 400 || p.z > 8190 || p.x < 0 || p.x > 4095 || p.y < 0 || p.y > 4095) {
    touchPress.reject();
    return;
  }
  touchPress.accept(millis());
  handleRawTouch(p.x, p.y, p.z);
}
void executionTick() {
  updateHardware();
  delay(1);
  if (ESP.getFreeHeap() < 18000)
    throw mm::Error("Low heap: execution stopped");
  processSerial();
  pollTouch();
  if (cancelRun)
    throw mm::Error("Stopped by user");
}
void runScript(bool reset) {
  if (running)
    return;
  running = true;
  setPhase(device::Phase::Running);
  cancelRun = false;
  consoleText.clear();
  consoleScroll = 0;
  view = Result;
  showConsole = true;
  draw();
  header("RUNNING / tap STOP", "STOP");
  uint32_t start = millis();
  bool recoverySaved = true;
  try {
    errorNavigable = false;
    plotTools.reset();
    recoverySaved = saveBeforeExecution();
    engine.run(editor, reset, filename);
    status = "Done in " + std::to_string(millis() - start) + " ms";
    logText("\n[OK] " + status + " heap=" + std::to_string(ESP.getFreeHeap()) + "\n");
    showConsole = !recoverySaved || !engine.plot.hasData();
    setPhase(device::Phase::Success);
  } catch (const mm::Error& e) {
    setPhase(cancelRun ? device::Phase::Stopped : device::Phase::Error);
    status = "Execution error";
    errorFile = e.file;
    errorLine = e.line;
    errorColumn = e.column;
    errorMessage = e.message;
    errorNavigable = errorLine > 0;
    logText(std::string("\n[ERROR] ") + e.what() + "\n");
    showConsole = true;
  } catch (const std::exception& e) {
    setPhase(device::Phase::Error);
    status = "Execution failed";
    logText(std::string("\n[ERROR] ") + e.what() + "\n");
    showConsole = true;
  }
  running = false;
  view = Result;
  draw();
}
void selfTest() {
  if (running)
    return;
  std::string saved = editor;
  setPhase(device::Phase::Running);
  running = true;
  consoleText.clear();
  consoleScroll = 0;
  cancelRun = false;
  view = Result;
  showConsole = true;
  draw();
  bool recoverySaved = true;
  try {
    recoverySaved = saveBeforeExecution();
  } catch (const std::exception& error) {
    logText(std::string("[ERROR] Cannot protect editor: ") + error.what() + "\n");
    setPhase(device::Phase::Error);
    running = false;
    draw();
    return;
  }
  int passed = 0;
  uint32_t startHeap = ESP.getFreeHeap();
  for (int i = 0; i < LAB_COUNT; ++i) {
    try {
      logText(std::string("TEST ") + LABS[i].name + "\n");
      engine.run(LABS[i].source, true);
      ++passed;
      logText("PASS " + std::string(LABS[i].name) + " heap=" + std::to_string(ESP.getFreeHeap()) +
              " stack=" + std::to_string(uxTaskGetStackHighWaterMark(nullptr)) + "\n");
    } catch (const std::exception& e) {
      logText(std::string("FAIL ") + LABS[i].name + ": " + e.what() + "\n");
    }
    if (cancelRun)
      break;
    updateHardware();
    delay(5);
  }
  setPhase(cancelRun             ? device::Phase::Stopped
           : passed == LAB_COUNT ? device::Phase::Success
                                 : device::Phase::Error);
  engine.vars.clear();
  engine.plot.clear();
  logText("TEST SUMMARY " + std::to_string(passed) + "/10 heap_before=" +
          std::to_string(startHeap) + " heap_after=" + std::to_string(ESP.getFreeHeap()) +
          " min_heap=" + std::to_string(ESP.getMinFreeHeap()) + "\n");
  if (!recoverySaved) {
    logText("[WARN] Editor recovery was not saved.\n");
    setPhase(device::Phase::Error);
  }
  editor = saved;
  running = false;
  draw();
}
void screenshot() {
  Serial.print("P6\n320 240\n255\n");
  uint8_t row[320 * 3];
  for (int y = 0; y < 240; ++y) {
    tft.readRectRGB(0, y, 320, 1, row);
    Serial.write(row, sizeof row);
  }
  Serial.flush();
}
void commandError(const std::string& message) {
  status = message;
  setPhase(device::Phase::Error);
  Serial.println(("ERROR " + message).c_str());
}
template <typename T>
void benchmarkPrecision(const char* name) {
  uint32_t before = ESP.getFreeHeap();
  std::vector<std::complex<T>> values(2048);
  uint32_t allocated = before - ESP.getFreeHeap();
  for (size_t i = 0; i < values.size(); ++i) values[i] = {T(i % 17) * T(.01), T(.001)};
  volatile T total = 0;
  uint32_t start = micros();
  for (int pass = 0; pass < 32; ++pass) {
    T sum = 0;
    for (auto value : values) sum += std::norm(value);
    total = sum;
  }
  uint32_t elapsed = micros() - start;
  volatile T accumulated = 1;
  for (int i = 0; i < 10000; ++i) accumulated = accumulated + T(1e-8);
  Serial.printf(
      "PRECISION %s vector_bytes=%u allocation=%u dot32_us=%u accumulation_error=%.9g "
      "checksum=%.7g\n",
      name, unsigned(values.size() * sizeof(values[0])), allocated, elapsed,
      double(accumulated) - 1.0001, double(total));
}
void command(const std::string& s) {
  size_t split = s.find(' ');
  std::string cmd = s.substr(0, split), arg = split == s.npos ? "" : s.substr(split + 1);
  if (cmd == "STOP" || s == "\x03") {
    cancelRun = true;
    Serial.println("STOP requested");
    return;
  }
  if (cmd == "TAP" || cmd == "RAWTOUCH" || cmd == "MAPTOUCH") {
    std::istringstream in(arg);
    int x, y, z = 600;
    std::string extra;
    bool parsed = bool(in >> x >> y);
    if (cmd == "RAWTOUCH")
      parsed = parsed && bool(in >> z);
    if (!parsed || (in >> extra)) {
      commandError("invalid touch coordinates");
      return;
    }
    if (cmd == "TAP") {
      if (x < 0 || x >= 320 || y < 0 || y >= 240) {
        commandError("touch coordinates out of range");
        return;
      }
      tap(x, y);
      Serial.println("TAP OK");
      return;
    }
    device::Point point;
    if (!device::mapTouch(deviceSettings.calibration, deviceSettings.screenRotation, x, y, point) ||
        z < 400 || z > 8190) {
      commandError("invalid raw touch");
      return;
    }
    if (cmd == "RAWTOUCH") {
      handleRawTouch(x, y, z);
      Serial.println("RAWTOUCH OK");
    } else
      Serial.printf("MAPPED %d %d\n", point.x, point.y);
    return;
  }
  if (cmd == "UISTATE") {
    Serial.printf(
        "UISTATE view=%d cursor=%u anchor=%d keyboard=%d readonly=%d undo=%u redo=%u history=%u "
        "command=%s\n",
        int(view), unsigned(cursor), editState.anchor, editState.keyboard, originalReadOnly,
        unsigned(editState.undo.size()), unsigned(editState.redo.size()),
        unsigned(commandHistory.items.size()), commandBuffer.c_str());
    Serial.printf(
        "PLOTTOOLS enabled=%d panel=%d cursor=%d a=%d b=%d ax=%.8g ay=%.8g bx=%.8g by=%.8g "
        "bounds=%.8g,%.8g,%.8g,%.8g\n",
        plotTools.enabled, plotTools.panel, plotTools.cursor, plotTools.selected[0],
        plotTools.selected[1], plotTools.x[0], plotTools.y[0], plotTools.x[1], plotTools.y[1],
        plotTools.bounds.xmin, plotTools.bounds.xmax, plotTools.bounds.ymin, plotTools.bounds.ymax);
    return;
  }
  if (cmd == "SCREEN") {
    screenshot();
    return;
  }
  if (cmd == "DEVICE") {
    printDeviceSettings();
    return;
  }
  if (cmd == "STATUS" && running) {
    Serial.printf("BUSY phase=%s steps=%u heap=%u\n", device::phaseName(phase),
                  unsigned(engine.steps), ESP.getFreeHeap());
    return;
  }
  if (waitingInput) {
    inputBuffer = s;
    waitingInput = false;
    return;
  }
  if (running) {
    Serial.println("BUSY (STOP to cancel)");
    return;
  }
  if (cmd == "ROTATE" || cmd == "CAL" || cmd == "RGB" || cmd == "LDR" || cmd == "BRIGHTNESS" ||
      cmd == "AUTOBRIGHT" || cmd == "INVERT" || cmd == "THEME" || cmd == "LDRMODE") {
    auto next = deviceSettings;
    std::istringstream in(arg);
    std::string extra;
    bool valid = false;
    if (cmd == "ROTATE") {
      if (arg == "180") {
        next.screenRotation = next.screenRotation == 1 ? 3 : 1;
        valid = true;
      } else {
        int r;
        if ((in >> r) && !(in >> extra) && device::landscape(r)) {
          next.screenRotation = r;
          valid = true;
        }
      }
    } else if (cmd == "CAL") {
      if (arg == "RESET") {
        next.calibration = config::TouchCalibration;
        valid = true;
      } else {
        int x0, x1, y0, y1, swap, ref;
        if ((in >> x0 >> x1 >> y0 >> y1 >> swap >> ref) && !(in >> extra) &&
            (swap == 0 || swap == 1)) {
          next.calibration = {x0, x1, y0, y1, bool(swap), ref};
          valid = true;
        }
      }
    } else if (cmd == "RGB") {
      int r, g, b, low;
      if ((in >> r >> g >> b >> low) && !(in >> extra) && (low == 0 || low == 1)) {
        next.rgb = {r, g, b, bool(low)};
        valid = true;
      }
    } else if (cmd == "LDR") {
      int pin, dark, bright;
      if (in >> pin) {
        in >> std::ws;
        if (in.eof()) {
          next.brightness.ldrPin = pin;
          valid = true;
        } else if ((in >> dark >> bright) && !(in >> extra)) {
          next.brightness.ldrPin = pin;
          next.brightness.darkAdc = dark;
          next.brightness.brightAdc = bright;
          valid = true;
        }
      }
    } else if (cmd == "LDRMODE") {
      if (arg == "INVERSE" || arg == "NORMAL") {
        bool inverse = arg == "INVERSE";
        if ((next.brightness.darkAdc > next.brightness.brightAdc) != inverse)
          std::swap(next.brightness.darkAdc, next.brightness.brightAdc);
        valid = true;
      }
    } else if (cmd == "BRIGHTNESS") {
      int duty;
      if ((in >> duty) && !(in >> extra)) {
        next.brightness.manualDuty = duty;
        next.brightness.automatic = false;
        valid = true;
      }
    } else if (cmd == "INVERT") {
      if (arg == "ON" || arg == "on") {
        next.inverted = true;
        valid = true;
      } else if (arg == "OFF" || arg == "off") {
        next.inverted = false;
        valid = true;
      }
    } else if (cmd == "THEME") {
      if (arg == "LIGHT" || arg == "light") {
        next.lightTheme = true;
        valid = true;
      } else if (arg == "DARK" || arg == "dark") {
        next.lightTheme = false;
        valid = true;
      }
    } else if (cmd == "AUTOBRIGHT") {
      if (arg == "ON" || arg == "on") {
        next.brightness.automatic = true;
        valid = true;
      } else if (arg == "OFF" || arg == "off") {
        next.brightness.automatic = false;
        valid = true;
      }
    }
    if (!valid || !next.valid()) {
      commandError("invalid device configuration");
      return;
    }
    if (saveDeviceSettings(next)) {
      Serial.println("DEVICE SAVED");
      printDeviceSettings();
    } else
      Serial.println(("ERROR " + status).c_str());
    draw();
    return;
  }
  if (cmd == "BENCH") {
    benchmarkPrecision<float>("float");
    benchmarkPrecision<double>("double");
    Serial.println("BENCH DONE");
    return;
  }
  if (cmd == "CLEAR_RUN") {
    runScript(true);
    return;
  }
  if (cmd == "GOTOERROR") {
    goToError();
    Serial.println("ERROR LOCATION");
    return;
  }
  if (cmd == "UI") {
    if (arg == "WORKSPACE") {
      workspacePage = 0;
      view = Workspace;
    } else if (arg == "CONSOLE")
      view = Console;
    else if (arg == "TOOLS")
      view = EditTools;
    else if (arg == "GUIDES") {
      view = Labs;
      filePage = 0;
    }
    draw();
    Serial.println("UI READY");
    return;
  }
  if (cmd == "SPLASH") {
    if (arg == "1" || arg == "2") {
      drawSplashPage(arg == "1" ? 0 : 1);
      Serial.println("SPLASH PREVIEW");
    } else
      commandError("SPLASH 1 or 2");
    return;
  }
  if (cmd == "HELP") {
    Serial.println(
        "LOAD name | SAVE name | REMOVE name | PUT name ... .END | BEGIN ... .END | RUN | LIST | "
        "TEST | STATUS | CLEAR_RUN | GOTOERROR | UI WORKSPACE/CONSOLE/TOOLS/GUIDES | UISTATE | "
        "BENCH | "
        "SCREEN | TAP x y | DEVICE | ROTATE 180/1/3 | CAL RESET/x0 x1 y0 y1 swap ref | RGB r g b "
        "activeLow | LDR pin [dark bright] | LDRMODE INVERSE/NORMAL | BRIGHTNESS duty | AUTOBRIGHT "
        "ON/OFF | INVERT ON/OFF | "
        "THEME DARK/LIGHT | STOP | MATLAB "
        "expression");
  } else if (cmd == "STATUS") {
    Serial.printf(
        "READY heap=%u min_heap=%u stack=%u file=%s view=%d bytes=%u fs=%d scroll=%d dirty=%d "
        "input=%d\n",
        ESP.getFreeHeap(), ESP.getMinFreeHeap(), uxTaskGetStackHighWaterMark(nullptr),
        filename.c_str(), int(view), unsigned(editor.size()), fsReady, consoleScroll, dirty,
        waitingInput);
  } else if (cmd == "LIST") {
    listFiles();
    for (auto& n : files) Serial.println(n.c_str());
    Serial.println("END LIST");
  } else if (cmd == "LOAD") {
    std::string n = scriptName(arg);
    if (!validName(n) || !fsReady || !LittleFS.exists(("/" + n).c_str()))
      commandError("file not found");
    else {
      std::string source = readText(n);
      File file = LittleFS.open(("/" + n).c_str(), "r");
      if (!file || file.size() > mm::MAX_SCRIPT) {
        commandError("file unreadable or too large");
        return;
      }
      loadScript(n, source);
      Serial.println("BEGIN SCRIPT");
      Serial.print(source.c_str());
      if (!source.empty() && source.back() != '\n')
        Serial.println();
      Serial.println("END SCRIPT");
    }
  } else if (cmd == "REMOVE") {
    std::string n = scriptName(arg);
    if (!validName(n))
      commandError("invalid file name");
    else if (fsReady && LittleFS.remove(("/" + n).c_str()))
      Serial.println(("REMOVED " + n).c_str());
    else
      commandError("remove failed");
  } else if (cmd == "SAVE") {
    if (originalReadOnly || preview.active) {
      saveCurrent();
      Serial.println(status.c_str());
      draw();
      return;
    }
    if (arg.size()) {
      std::string n = scriptName(arg);
      if (!validName(n)) {
        commandError("invalid file name");
        return;
      }
      filename = n;
    }
    saveCurrent();
    Serial.println(status.c_str());
    draw();
  } else if (cmd == "PUT" || cmd == "BEGIN") {
    if (cmd == "PUT" && !validName(scriptName(arg))) {
      commandError("invalid file name");
      return;
    }
    uploading = true;
    uploadFailed = false;
    uploadBuffer.clear();
    uploadName = cmd == "PUT" ? scriptName(arg) : "";
    Serial.println("READY send script; .END on its own line finishes; .ABORT cancels");
  } else if (cmd == "RUN")
    runScript();
  else if (cmd == "TEST")
    selfTest();
  else if (cmd == "SCREEN")
    screenshot();
  else if (cmd == "PIXEL") {
    int x, y;
    if (sscanf(arg.c_str(), "%d %d", &x, &y) == 2)
      Serial.printf("PIXEL %d %d %04x\n", x, y, tft.readPixel(x, y));
  } else if (cmd == "LCDID") {
    Serial.printf("LCD D3=%02x %02x %02x %02x MADCTL=%02x PIXFMT=%02x\n", tft.readcommand8(0xD3, 0),
                  tft.readcommand8(0xD3, 1), tft.readcommand8(0xD3, 2), tft.readcommand8(0xD3, 3),
                  tft.readcommand8(0x0B, 0), tft.readcommand8(0x0C, 0));
  } else if (cmd == "TOUCH") {
    prepareTouch();
    touch.isrWake = true;
    TS_Point p = touch.getPoint();
    Serial.printf("TOUCH raw=%d,%d pressure=%d irq=%d\n", p.x, p.y, p.z, digitalRead(36));
  } else if (cmd == "EDITOR") {
    view = Editor;
    draw();
  } else if (cmd == "BUFFER") {
    Serial.println("BEGIN SCRIPT");
    Serial.print(editor.c_str());
    Serial.println("\nEND SCRIPT");
  } else if (!s.empty()) {
    running = true;
    setPhase(device::Phase::Running);
    cancelRun = false;
    consoleText.clear();
    consoleScroll = 0;
    bool recoverySaved = true;
    try {
      errorNavigable = false;
      plotTools.reset();
      recoverySaved = saveBeforeExecution();
      engine.run(s, false, "<console>");
      Serial.println("REPL OK");
      setPhase(device::Phase::Success);
    } catch (const std::exception& e) {
      setPhase(cancelRun ? device::Phase::Stopped : device::Phase::Error);
      logText(std::string("ERROR ") + e.what() + "\n");
    }
    running = false;
    view = Result;
    showConsole = !recoverySaved || !engine.plot.hasData();
    draw();
  }
}
void processSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 3) {
      cancelRun = true;
      uploading = false;
      uploadFailed = false;
      uploadBuffer.clear();
      serialLine.clear();
      lineOverflow = false;
      continue;
    }
    if (c == '\r')
      continue;
    if (c != '\n') {
      if (lineOverflow)
        continue;
      if (serialLine.size() < mm::MAX_SCRIPT)
        serialLine += c;
      else {
        serialLine.clear();
        lineOverflow = true;
        if (uploading) {
          uploadFailed = true;
          uploadBuffer.clear();
        }
        setPhase(device::Phase::Error);
        commandError("serial line too long; discarded");
      }
      continue;
    }
    if (lineOverflow) {
      lineOverflow = false;
      serialLine.clear();
      continue;
    }
    std::string s = std::move(serialLine);
    serialLine.clear();
    if (uploading) {
      if (s == ".ABORT") {
        uploading = false;
        uploadFailed = false;
        uploadBuffer.clear();
        setPhase(device::Phase::Ready);
        Serial.println("ABORTED");
      } else if (s == ".END") {
        uploading = false;
        if (uploadFailed) {
          Serial.println("UPLOAD REJECTED");
          setPhase(device::Phase::Error);
        } else if (uploadName.size() && !writeText(uploadName, uploadBuffer)) {
          commandError("save failed");
          setPhase(device::Phase::Error);
        } else {
          loadScript(uploadName.empty() ? filename : uploadName, uploadBuffer);
          changed();
          Serial.println("UPLOAD OK");
        }
        uploadBuffer.clear();
        uploadFailed = false;
      } else if (!uploadFailed) {
        if (uploadBuffer.size() + s.size() + 1 <= mm::MAX_SCRIPT)
          uploadBuffer += s + "\n";
        else {
          uploadBuffer.clear();
          uploadFailed = true;
          setPhase(device::Phase::Error);
          commandError("script limit exceeded; discard until .END or .ABORT");
        }
      }
    } else
      command(s);
  }
}
void executeConsole() {
  std::string submitted = commandBuffer;
  commandHistory.add(submitted);
  commandBuffer.clear();
  if (!submitted.empty()) {
    logText(">> " + submitted + "\n");
    command(submitted);
  }
  view = Console;
  draw();
}
void goToError() {
  if (!errorNavigable)
    return;
  if (!errorFile.empty() && errorFile != filename) {
    if (errorFile == "<console>" || !validName(errorFile))
      return;
    std::string source = readText(errorFile);
    if (source.empty())
      return;
    if (preview.active)
      restorePreview();
    preview = {true, dirty, originalReadOnly, editor, filename, cursor};
    editor = std::move(source);
    filename = errorFile;
    originalReadOnly = true;
    dirty = false;
    topLine = hscroll = 0;
  }
  auto starts = lineStarts();
  size_t row = std::min(size_t(std::max(1, errorLine) - 1), starts.size() - 1);
  size_t end = editor.find('\n', starts[row]);
  if (end == std::string::npos)
    end = editor.size();
  cursor = std::min(end, starts[row] + size_t(std::max(1, errorColumn) - 1));
  editState.keyboard = false;
  view = Editor;
  status = errorMessage;
  keepCursor();
  draw();
}
void setup() {
  Serial.setRxBufferSize(4096);
  Serial.begin(115200);
  delay(250);
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
  // Optional RGB pins remain inputs until validated settings configure them.
  tft.init();
  prefs.begin("minimat", false);
  loadDeviceSettings();
  ledcSetup(0, 5000, 8);
  ledcAttachPin(TFT_BL, 0);
  configureHardware(device::Settings{});
  setPhase(device::Phase::Boot);
  showSplash();
  tft.fillScreen(BG);
  text(35, 100, "MINIMAT / starting...", ACCENT);
  pinMode(33, OUTPUT);
  digitalWrite(33, HIGH);
  touch.begin(tft.getSPIinstance());
  touch.setRotation(config::TouchRotation);
  fsReady = LittleFS.begin(false);
  if (!fsReady) {
    Serial.println("LittleFS mount failed: attempting first-boot format");
    fsReady = LittleFS.begin(true);
  }
  if (fsReady) {
    for (const auto& helper : HELPERS)
      if (!LittleFS.exists((std::string("/") + helper.name).c_str()))
        writeText(helper.name, helper.source);
    for (int i = 0; i < LAB_COUNT; ++i)
      if (!LittleFS.exists((std::string("/") + LABS[i].name).c_str()))
        writeText(LABS[i].name, LABS[i].source);
  }
  engine.output = logText;
  engine.tick = executionTick;
  engine.guard = []() {
    uint8_t marker;
    uintptr_t remaining = reinterpret_cast<uintptr_t>(&marker) -
                          reinterpret_cast<uintptr_t>(pxTaskGetStackStart(nullptr));
    if (remaining < 10000)
      throw mm::Error("Stack safety limit: simplify nested expressions");
    // Walking the ESP32 heap for every parser descent makes otherwise tiny loops
    // needlessly expensive. Stack headroom is checked every time; heap headroom
    // is sampled here and at each cooperative execution tick.
    static uint32_t checks = 0;
    if ((++checks & 31) == 0 && ESP.getFreeHeap() < 18000)
      throw mm::Error("Heap safety limit");
  };
  engine.readFile = readText;
  engine.input = [](const std::string& prompt) {
    inputPrompt = prompt;
    inputBuffer.clear();
    waitingInput = true;
    setPhase(device::Phase::WaitingInput);
    View previous = view;
    view = Editor;
    draw();
    Serial.print(("INPUT " + prompt + "\n").c_str());
    while (waitingInput) {
      updateHardware();
      delay(5);
      processSerial();
      pollTouch();
      if (cancelRun)
        break;
    }
    waitingInput = false;
    view = previous;
    if (cancelRun)
      throw mm::Error("Input cancelled");
    mm::Engine entry;
    entry.vars = engine.vars;
    entry.readFile = engine.readFile;
    entry.guard = engine.guard;
    entry.tick = executionTick;
    auto value = entry.eval(inputBuffer);
    setPhase(device::Phase::Running);
    return value;
  };
  editState.keyboard = prefs.getBool("keyboard", true);
  editState.indent = prefs.getBool("indent", true);
  for (int i = 0; i < 10; ++i) {
    guideValues[i] =
        prefs.getString(("guide" + std::to_string(i)).c_str(), Guides[i].initial).c_str();
    char* tail = nullptr;
    double value = std::strtod(guideValues[i].c_str(), &tail);
    if (guideValues[i].empty() || *tail || !std::isfinite(value) || value < Guides[i].minimum ||
        value > Guides[i].maximum || (i == 6 && value != std::floor(value)))
      guideValues[i] = Guides[i].initial;
  }
  originalReadOnly = prefs.getBool("readonly", false);
  bool hasRecovery = fsReady && LittleFS.exists("/autosave.m");
  editor = readText("autosave.m");
  std::string last = readText("last.txt");
  if (validName(last))
    filename = last;
  if (!hasRecovery) {
    editor = LABS[2].source;
    filename = LABS[2].name;
  }
  status = fsReady ? "Ready - MENU for 10 labs" : "LittleFS failed";
  setPhase(fsReady ? device::Phase::Ready : device::Phase::Error);
  touchPress.accepted = digitalRead(36) == LOW;
  draw();
  Serial.printf("\nMINIMAT READY heap=%u flash=%u LittleFS=%d labs=%d uptime=%u\n",
                ESP.getFreeHeap(), ESP.getFlashChipSize(), fsReady, LAB_COUNT, millis());
  Serial.println("HELP for commands. TEST runs 10 labs. 115200 baud.");
}
void loop() {
  updateHardware();
  processSerial();
  pollTouch();
  if (recoveryPending() && fsReady && millis() - editedAt > 2500 && !running) {
    if (saveRecovery())
      status = "Autosaved recovery buffer";
    else {
      status = "Recovery save failed";
      setPhase(device::Phase::Error);
      editedAt = millis();  // Retry after the debounce interval, not every loop tick.
    }
  }
  delay(5);
}

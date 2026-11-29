#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <soc/soc.h>
#include <soc/spi_reg.h>

#include <climits>
#include <memory>

#include "BuiltinLabs.h"
#include "MiniMat.h"
SET_LOOP_TASK_STACK_SIZE(32768);
TFT_eSPI tft;

XPT2046_Touchscreen touch(33, 36);
Preferences prefs;
mm::Engine engine;
constexpr uint16_t BG = 0x0842, PANEL = 0x18E5, INK = 0xEF7D, ACCENT = 0x05D6, MUTED = 0x8C91;
enum View { Editor, Result, Menu, Files, Labs, Name, Calibrate, Help };
View view = Editor;
std::string editor, filename = "scratch.m", consoleText, status = "Ready", nameBuffer;
std::string inputBuffer, inputPrompt;
bool symbols = false, shift = false, dirty = false, fsReady = false, running = false,
     cancelRun = false, waitingInput = false;
size_t cursor = 0;
int topLine = 0, hscroll = 0, consoleScroll = 0, filePage = 0;
bool showConsole = false;
uint32_t editedAt = 0, lastTouch = 0;
bool touchDown = false;
int calX0 = 200, calX1 = 3800, calY0 = 200, calY1 = 3800, calStep = 0;
int calRawX[4], calRawY[4];
std::vector<std::string> files;
std::string serialLine, uploadBuffer, uploadName;
bool uploading = false;
const char* letters[3] = {"qwertyuiop", "asdfghjkl'", "zxcvbnm,.;"};
const char* symkeys[3] = {"1234567890", "+-*/^=()[]", "<>:&|~_\\%!"};
void draw();
void tap(int x, int y);
void command(const std::string& s);
void runScript(bool selftest = false);
void processSerial();
std::string readText(const std::string& name) {
  if (!fsReady || !LittleFS.exists(("/" + name).c_str()))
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
    if (!isalnum(c) && c != '_' && c != '-' && c != '.')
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
void logText(const std::string& s) {
  Serial.print(s.c_str());
  consoleText += s;
  if (consoleText.size() > 6000)
    consoleText.erase(0, consoleText.size() - 6000);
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
  if (ln >= topLine + 6)
    topLine = ln - 5;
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
void drawEditor() {
  header(waitingInput ? "INPUT" : view == Name ? "SAVE AS" : filename, "MENU");
  if (waitingInput) {
    text(4, 32, inputPrompt.substr(0, 51), ACCENT);
    text(4, 65, inputBuffer.substr(0, 50) + "_", INK);
  } else if (view == Name) {
    text(5, 35, "File name (.m added automatically)", MUTED);
    text(5, 65, nameBuffer + "_", ACCENT);
    button(220, 90, 100, 27, "SAVE", ACCENT);
  } else {
    button(220, 0, 50, 24, running ? "STOP" : "RUN", ACCENT);
    auto starts = lineStarts();
    keepCursor();
    int curline = std::upper_bound(starts.begin(), starts.end(), cursor) - starts.begin() - 1;
    for (int row = 0; row < 6; ++row) {
      int line = topLine + row;
      if (line >= int(starts.size()))
        break;
      size_t start = starts[line], end = editor.find('\n', start);
      if (end == std::string::npos)
        end = editor.size();
      text(0, 28 + row * 12, std::to_string(line + 1), MUTED);
      if (size_t(hscroll) < end - start)
        text(24, 28 + row * 12,
             editor.substr(start + hscroll, std::min(size_t(48), end - start - hscroll)));
      if (line == curline) {
        int x = 24 + (cursor - start - hscroll) * 6;
        tft.drawFastVLine(x, 27 + row * 12, 10, ACCENT);
      }
    }
    text(4, 105, status.substr(0, 35), MUTED);
    button(222, 100, 48, 20, "PgUp");
    button(270, 100, 50, 20, "PgDn");
  }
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
// Liang-Barsky clipping prevents large or out-of-range coordinates reaching the TFT driver.
bool clip(float& x0, float& y0, float& x1, float& y1, float xmin, float xmax, float ymin,
          float ymax) {
  float dx = x1 - x0, dy = y1 - y0, p[] = {-dx, dx, -dy, dy},
        q[] = {x0 - xmin, xmax - x0, y0 - ymin, ymax - y0}, lo = 0, hi = 1;
  for (int i = 0; i < 4; ++i) {
    if (p[i] == 0) {
      if (q[i] < 0)
        return false;
    } else {
      float r = q[i] / p[i];
      if (p[i] < 0)
        lo = std::max(lo, r);
      else
        hi = std::min(hi, r);
      if (lo > hi)
        return false;
    }
  }
  float ox = x0, oy = y0;
  x0 = ox + lo * dx;
  y0 = oy + lo * dy;
  x1 = ox + hi * dx;
  y1 = oy + hi * dy;
  return true;
}
void drawPlotArea(const mm::PlotPanel& p, int width, int height) {
  float xmin = INFINITY, xmax = -INFINITY, ymin = INFINITY, ymax = -INFINITY;
  bool stem = false;
  for (auto& c : p.curves) {
    stem |= c.stem;
    for (size_t i = 0; i < c.x.size(); ++i)
      if (std::isfinite(c.x[i]) && std::isfinite(c.y[i])) {
        xmin = std::min(xmin, c.x[i]);
        xmax = std::max(xmax, c.x[i]);
        ymin = std::min(ymin, c.y[i]);
        ymax = std::max(ymax, c.y[i]);
      }
  }
  if (!std::isfinite(xmin)) {
    text(50, 100, "No finite plot data");
    return;
  }
  if (stem) {
    ymin = std::min(ymin, 0.f);
    ymax = std::max(ymax, 0.f);
  }
  if (xmin == xmax) {
    xmin -= 1;
    xmax += 1;
  }
  if (ymin == ymax) {
    ymin -= 1;
    ymax += 1;
  }
  float pad = (ymax - ymin) * .06f;
  ymin -= pad;
  ymax += pad;
  if (p.manual) {
    xmin = p.xmin;
    xmax = p.xmax;
    ymin = p.ymin;
    ymax = p.ymax;
  }
  const int left = width < 220 ? 30 : 42, right = width - 12, top = 23, bottom = height - 38;
  auto px = [&](float x) { return left + (x - xmin) / (xmax - xmin) * (right - left); };
  auto py = [&](float y) { return bottom - (y - ymin) / (ymax - ymin) * (bottom - top); };
  if (p.grid) {
    for (int i = 0; i <= 5; ++i) {
      int x = left + i * (right - left) / 5, y = top + i * (bottom - top) / 5;
      tft.drawFastVLine(x, top, bottom - top, 0x2104);
      tft.drawFastHLine(left, y, right - left, 0x2104);
    }
  }
  tft.drawRect(left, top, right - left + 1, bottom - top + 1, MUTED);
  if (ymin <= 0 && ymax >= 0)
    tft.drawFastHLine(left, py(0), right - left, MUTED);
  if (xmin <= 0 && xmax >= 0)
    tft.drawFastVLine(px(0), top, bottom - top, MUTED);
  char b[32];
  for (int k = 0; k <= 4; ++k) {
    float x = xmin + (xmax - xmin) * k / 4, y = ymin + (ymax - ymin) * k / 4;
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
      float x0 = c.x[i], y0 = c.y[i], x1 = x0, y1 = c.stem ? 0 : y0;
      bool line = c.stem;
      if (!c.stem && i > 0 && std::isfinite(c.x[i - 1]) && std::isfinite(c.y[i - 1])) {
        x1 = c.x[i - 1];
        y1 = c.y[i - 1];
        line = c.style != ".";
      }
      if (line && clip(x0, y0, x1, y1, xmin, xmax, ymin, ymax))
        tft.drawLine(px(x0), py(y0), px(x1), py(y1), color);
      if ((marker || c.stem) && c.x[i] >= xmin && c.x[i] <= xmax && c.y[i] >= ymin &&
          c.y[i] <= ymax)
        tft.fillCircle(px(c.x[i]), py(c.y[i]), 2, color);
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
  if (view == Editor || view == Name) {
    drawEditor();
    return;
  }
  if (view == Result) {
    header(showConsole ? "CONSOLE" : "PLOT");
    button(205, 0, 65, 24, showConsole ? "PLOT" : "TEXT");
    if (!showConsole && engine.plot.hasData())
      drawPlot();
    else {
      auto lines = consoleLines();
      int start = std::max(0, int(lines.size()) - 17 - consoleScroll);
      for (int i = 0; i < 17 && start + i < int(lines.size()); ++i)
        text(4, 29 + i * 11, lines[start + i]);
      button(220, 216, 50, 24, "UP");
      button(270, 216, 50, 24, "DOWN");
    }
    return;
  }
  if (view == Menu) {
    header("MINIMAT / MENU");
    const char* names[] = {
        "Save",         "Save as...",        "Load .m file",          "Pre-burned labs (10)",
        "Clear editor", "Touch calibration", "Help / Serial commands"};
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
    const char* h[] = {"RUN executes editor. BACK returns.",
                       "Tap text to position cursor.",
                       "123: symbols; shift: upper case.",
                       "Menu: save, load, 10 built-in labs.",
                       "USB Serial: 115200 baud",
                       "LOAD name / SAVE name / RUN / LIST",
                       "PUT name then script, then .END",
                       "REPL: send a MATLAB expression.",
                       "BEGIN then script then .END: edit",
                       "TEST: execute all 10 built-in labs",
                       "STOP / Ctrl-C: cancel execution",
                       "INPUT uses keyboard or serial.",
                       "Limits: 2048 elements per array;",
                       "16KB script; 8192 workspace cells.",
                       "Single precision; numeric subset.",
                       "Bounded symbolic calculus included."};
    for (int i = 0; i < 16; ++i) text(5, 29 + i * 12, h[i], i == 4 ? ACCENT : INK);
  }
}
void changed() {
  dirty = true;
  editedAt = millis();
  status = "Edited";
}
void insertText(const std::string& s) {
  std::string& target = waitingInput ? inputBuffer : view == Name ? nameBuffer : editor;
  size_t pos = waitingInput || view == Name ? target.size() : cursor;
  if (target.size() + s.size() > mm::MAX_SCRIPT) {
    status = "16KB script limit";
    return;
  }
  target.insert(pos, s);
  if (!waitingInput && view != Name) {
    cursor += s.size();
    changed();
  }
}
void loadScript(const std::string& name, const std::string& source) {
  editor = source;
  filename = name;
  cursor = 0;
  topLine = hscroll = 0;
  dirty = false;
  status = "Loaded " + name;
  view = Editor;
  writeText("autosave.m", editor);
  writeText("last.txt", filename);
  draw();
}
void saveCurrent() {
  if (writeText(filename, editor)) {
    status = "Saved " + filename;
    dirty = false;
    writeText("last.txt", filename);
  } else
    status = "Save failed (filesystem)";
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
  if (running && !waitingInput) {
    if (x >= 270 && y < 24)
      cancelRun = true;
    return;
  }
  if (waitingInput || view == Editor || view == Name) {
    if (y < 24) {
      if (waitingInput) {
        waitingInput = false;
        cancelRun = true;
        return;
      }
      if (x >= 270) {
        view = Menu;
        draw();
        return;
      }
      if (view == Editor && x >= 220) {
        runScript();
        return;
      }
    }
    if (view == Name && y >= 90 && y < 120 && x >= 220) {
      std::string n = scriptName(nameBuffer);
      if (validName(n)) {
        filename = n;
        saveCurrent();
        view = Editor;
      } else
        status = "Use letters, numbers, _, -";
      draw();
      return;
    }
    if (y >= 120 && y < 192) {
      int row = (y - 120) / 24, col = x / 32;
      std::string k = symbols ? symkeys[row] : letters[row];
      char c = k[col];
      if (shift && !symbols)
        c = toupper(c);
      insertText(std::string(1, c));
    } else if (y >= 192 && y < 216) {
      if (x < 48)
        symbols = !symbols;
      else if (x < 96)
        shift = !shift;
      else if (x < 224)
        insertText(" ");
      else if (x < 272) {
        auto& v = waitingInput ? inputBuffer : view == Name ? nameBuffer : editor;
        if (waitingInput || view == Name) {
          if (v.size())
            v.pop_back();
        } else if (cursor) {
          v.erase(--cursor, 1);
          changed();
        }
      } else {
        if (waitingInput)
          waitingInput = false;
        else if (view == Name) {
          tap(230, 100);
          return;
        } else
          insertText("\n");
      }
    } else if (y >= 216) {
      if (waitingInput) {
        if (x >= 266)
          waitingInput = false;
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
    } else if (view == Editor && y >= 100) {
      if (x >= 270)
        moveVertical(6);
      else if (x >= 222)
        moveVertical(-6);
    } else if (view == Editor && y >= 27 && y < 100) {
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
    view = Editor;
    draw();
    return;
  }
  if (view == Result) {
    if (y < 24 && x >= 205) {
      showConsole = !showConsole;
      consoleScroll = 0;
    } else if (y >= 216 && x >= 220) {
      if (x < 270)
        consoleScroll += 10;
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
        editor.clear();
        cursor = 0;
        topLine = hscroll = 0;
        changed();
        view = Editor;
        break;
      case 5:
        calStep = 0;
        view = Calibrate;
        break;
      case 6:
        view = Help;
        break;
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
        if (view == Labs)
          loadScript(LABS[i].name, LABS[i].source);
        else {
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
void pollTouch() {
  if (digitalRead(36) == LOW)
    prepareTouch();
  bool down = digitalRead(36) == LOW && touch.touched();
  if (!down) {
    touchDown = false;
    return;
  }
  if (touchDown || millis() - lastTouch < 120)
    return;
  TS_Point p = touch.getPoint();
  if (p.z < 100)
    return;
  touchDown = true;
  lastTouch = millis();
  if (view == Calibrate) {
    int oldX = map(p.x, calX0, calX1, 0, 319), oldY = map(p.y, calY0, calY1, 0, 239);
    if (oldX >= 270 && oldY < 24) {
      view = Editor;
      draw();
      return;
    }
    calRawX[calStep] = p.x;
    calRawY[calStep] = p.y;
    if (++calStep == 4) {
      int xLeft = (calRawX[0] + calRawX[3]) / 2, xRight = (calRawX[1] + calRawX[2]) / 2,
          yTop = (calRawY[0] + calRawY[1]) / 2, yBottom = (calRawY[2] + calRawY[3]) / 2;
      if (abs(xRight - xLeft) > 500 && abs(yBottom - yTop) > 500) {
        calX0 = xLeft - (xRight - xLeft) * 20 / 280;
        calX1 = xLeft + (xRight - xLeft) * 300 / 280;
        calY0 = yTop - (yBottom - yTop) * 40 / 180;
        calY1 = yTop + (yBottom - yTop) * 200 / 180;
        prefs.putInt("x0", calX0);
        prefs.putInt("x1", calX1);
        prefs.putInt("y0", calY0);
        prefs.putInt("y1", calY1);
        status = "Touch calibration saved";
      } else
        status = "Calibration rejected: try again";
      view = Editor;
    }
    draw();
    return;
  }
  int x = constrain(map(p.x, calX0, calX1, 0, 319), 0L, 319L),
      y = constrain(map(p.y, calY0, calY1, 0, 239), 0L, 239L);
  tap(x, y);
}
void executionTick() {
  delay(1);
  if (ESP.getFreeHeap() < 18000)
    throw mm::Error("Low heap: execution stopped");
  processSerial();
  pollTouch();
  if (cancelRun)
    throw mm::Error("Stopped by user");
}
void runScript(bool) {
  if (running)
    return;
  running = true;
  cancelRun = false;
  consoleText.clear();
  consoleScroll = 0;
  view = Result;
  showConsole = true;
  draw();
  header("RUNNING / tap STOP", "STOP");
  uint32_t start = millis();
  try {
    engine.run(editor);
    status = "Done in " + std::to_string(millis() - start) + " ms";
    logText("\n[OK] " + status + " heap=" + std::to_string(ESP.getFreeHeap()) + "\n");
    showConsole = !engine.plot.hasData();
  } catch (const std::exception& e) {
    status = "Execution error";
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
  running = true;
  consoleText.clear();
  cancelRun = false;
  view = Result;
  showConsole = true;
  draw();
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
    delay(5);
  }
  engine.vars.clear();
  engine.plot.clear();
  logText("TEST SUMMARY " + std::to_string(passed) + "/10 heap_before=" +
          std::to_string(startHeap) + " heap_after=" + std::to_string(ESP.getFreeHeap()) +
          " min_heap=" + std::to_string(ESP.getMinFreeHeap()) + "\n");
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
void command(const std::string& s) {
  size_t split = s.find(' ');
  std::string cmd = s.substr(0, split), arg = split == s.npos ? "" : s.substr(split + 1);
  if (cmd == "STOP" || s == "\x03") {
    cancelRun = true;
    Serial.println("STOP requested");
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
  if (cmd == "HELP") {
    Serial.println(
        "LOAD name | SAVE name | REMOVE name | PUT name ... .END | BEGIN ... .END | RUN | LIST | "
        "TEST | STATUS | "
        "SCREEN | TAP x y | STOP | MATLAB expression");
  } else if (cmd == "STATUS") {
    Serial.printf("READY heap=%u min_heap=%u stack=%u file=%s view=%d bytes=%u fs=%d\n",
                  ESP.getFreeHeap(), ESP.getMinFreeHeap(), uxTaskGetStackHighWaterMark(nullptr),
                  filename.c_str(), int(view), unsigned(editor.size()), fsReady);
  } else if (cmd == "LIST") {
    listFiles();
    for (auto& n : files) Serial.println(n.c_str());
    Serial.println("END LIST");
  } else if (cmd == "LOAD") {
    std::string n = scriptName(arg), source = readText(n);
    if (!validName(n) || source.empty())
      Serial.println("ERROR file not found");
    else {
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
      Serial.println("ERROR invalid file name");
    else if (fsReady && LittleFS.remove(("/" + n).c_str()))
      Serial.println(("REMOVED " + n).c_str());
    else
      Serial.println("ERROR remove failed");
  } else if (cmd == "SAVE") {
    if (arg.size()) {
      std::string n = scriptName(arg);
      if (!validName(n)) {
        Serial.println("ERROR invalid file name");
        return;
      }
      filename = n;
    }
    saveCurrent();
    Serial.println(status.c_str());
    draw();
  } else if (cmd == "PUT" || cmd == "BEGIN") {
    if (cmd == "PUT" && !validName(scriptName(arg))) {
      Serial.println("ERROR invalid file name");
      return;
    }
    uploading = true;
    uploadBuffer.clear();
    uploadName = cmd == "PUT" ? scriptName(arg) : "";
    Serial.println("READY send script; .END on its own line finishes; .ABORT cancels");
  } else if (cmd == "RUN")
    runScript();
  else if (cmd == "TEST")
    selfTest();
  else if (cmd == "SCREEN")
    screenshot();
  else if (cmd == "TAP") {
    int x, y;
    if (sscanf(arg.c_str(), "%d %d", &x, &y) == 2 && x >= 0 && x < 320 && y >= 0 && y < 240) {
      tap(x, y);
      Serial.println("TAP OK");
    }
  } else if (cmd == "PIXEL") {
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
    cancelRun = false;
    consoleText.clear();
    try {
      engine.run(s);
      Serial.println("REPL OK");
    } catch (const std::exception& e) {
      logText(std::string("ERROR ") + e.what() + "\n");
    }
    running = false;
    view = Result;
    showConsole = !engine.plot.hasData();
    draw();
  }
}
void processSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 3) {
      cancelRun = true;
      uploading = false;
      serialLine.clear();
      continue;
    }
    if (c == '\r')
      continue;
    if (c != '\n') {
      if (serialLine.size() < mm::MAX_SCRIPT)
        serialLine += c;
      else {
        serialLine.clear();
        Serial.println("ERROR serial line too long");
      }
      continue;
    }
    std::string s = std::move(serialLine);
    serialLine.clear();
    if (uploading) {
      if (s == ".ABORT") {
        uploading = false;
        uploadBuffer.clear();
        Serial.println("ABORTED");
      } else if (s == ".END") {
        uploading = false;
        if (uploadName.size() && !writeText(uploadName, uploadBuffer))
          Serial.println("ERROR save failed");
        else {
          loadScript(uploadName.empty() ? filename : uploadName, uploadBuffer);
          changed();
          Serial.println("UPLOAD OK");
        }
        uploadBuffer.clear();
      } else if (uploadBuffer.size() + s.size() + 1 <= mm::MAX_SCRIPT)
        uploadBuffer += s + "\n";
      else {
        uploading = false;
        uploadBuffer.clear();
        Serial.println("ERROR script limit exceeded");
      }
    } else
      command(s);
  }
}
void setup() {
  Serial.begin(115200);
  delay(250);
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
  pinMode(4, OUTPUT);
  digitalWrite(4, HIGH);
  pinMode(16, OUTPUT);
  digitalWrite(16, HIGH);
  pinMode(17, OUTPUT);
  digitalWrite(17, HIGH);
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(BG);
  text(35, 100, "MINIMAT / starting...", ACCENT);
  pinMode(33, OUTPUT);
  digitalWrite(33, HIGH);
  touch.begin(tft.getSPIinstance());
  touch.setRotation(1);
  prefs.begin("minimat", false);
  calX0 = prefs.getInt("x0", 200);
  calX1 = prefs.getInt("x1", 3800);
  calY0 = prefs.getInt("y0", 200);
  calY1 = prefs.getInt("y1", 3800);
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
    View previous = view;
    view = Editor;
    draw();
    Serial.print(("INPUT " + prompt + "\n").c_str());
    while (waitingInput) {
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
    return engine.eval(inputBuffer);
  };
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
  draw();
  Serial.printf("\nMINIMAT READY heap=%u flash=%u LittleFS=%d labs=%d\n", ESP.getFreeHeap(),
                ESP.getFlashChipSize(), fsReady, LAB_COUNT);
  Serial.println("HELP for commands. TEST runs 10 labs. 115200 baud.");
}
void loop() {
  processSerial();
  pollTouch();
  if (dirty && fsReady && millis() - editedAt > 2500 && !running) {
    if (writeText("autosave.m", editor)) {
      dirty = false;
      status = "Autosaved recovery buffer";
      writeText("last.txt", filename);
    }
  }
  delay(5);
}

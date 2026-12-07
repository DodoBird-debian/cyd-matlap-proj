#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>

namespace device {
constexpr int Width = 320, Height = 240;
constexpr bool landscape(int rotation) {
  return rotation == 1 || rotation == 3;
}
// Ignore the unstable start of a press without blocking Serial or the UI.
// Coordinates are intentionally not stored here: read them only when ready().
struct TouchPress {
  bool pending = false, accepted = false, hasAccepted = false;
  uint32_t started = 0, lastAccepted = 0;
  bool ready(bool down, uint32_t now) {
    if (!down) {
      pending = accepted = false;
      return false;
    }
    if (accepted)
      return false;
    if (!pending) {
      pending = true;
      started = now;
      return false;
    }
    return uint32_t(now - started) >= 50 && (!hasAccepted || uint32_t(now - lastAccepted) >= 120);
  }
  void accept(uint32_t now) {
    accepted = hasAccepted = true;
    pending = false;
    lastAccepted = now;
  }
  void reject() {
    pending = false;
  }
};
struct Point {
  int x = 0, y = 0;
};
struct Calibration {
  int x0 = 200, x1 = 3800, y0 = 200, y1 = 3800;
  bool swapAxes = false;
  int referenceRotation = 1;
  bool valid() const {
    auto axis = [](int a, int b) {
      return a >= -1024 && a <= 5119 && b >= -1024 && b <= 5119 && std::abs(b - a) >= 500;
    };
    return landscape(referenceRotation) && axis(x0, x1) && axis(y0, y1);
  }
};
inline bool mapTouch(const Calibration& c, int screenRotation, int rawX, int rawY, Point& p) {
  if (!c.valid() || !landscape(screenRotation) || rawX < 0 || rawX > 4095 || rawY < 0 ||
      rawY > 4095)
    return false;
  if (c.swapAxes)
    std::swap(rawX, rawY);
  p.x = std::clamp(int(std::lround(double(rawX - c.x0) * 319 / (c.x1 - c.x0))), 0, 319);
  p.y = std::clamp(int(std::lround(double(rawY - c.y0) * 239 / (c.y1 - c.y0))), 0, 239);
  if (screenRotation != c.referenceRotation) {
    p.x = 319 - p.x;
    p.y = 239 - p.y;
  }
  return true;
}
// Crosses are measured in the current screen orientation; reversed axes and
// swapped sensor wiring are inferred and retained in the calibration itself.
inline bool fitCalibration(const std::array<Point, 4>& raw, int rotation, Calibration& result) {
  if (!landscape(rotation))
    return false;
  for (auto p : raw)
    if (p.x < 0 || p.x > 4095 || p.y < 0 || p.y > 4095)
      return false;
  const std::array<Point, 4> targets{{{20, 40}, {300, 40}, {300, 220}, {20, 220}}};
  double best = std::numeric_limits<double>::infinity();
  Calibration candidateBest;
  for (bool swap : {false, true}) {
    auto axis = [&](int i, bool x) { return (x != swap) ? raw[i].x : raw[i].y; };
    double left = (axis(0, true) + axis(3, true)) / 2.0,
           right = (axis(1, true) + axis(2, true)) / 2.0;
    double top = (axis(0, false) + axis(1, false)) / 2.0,
           bottom = (axis(2, false) + axis(3, false)) / 2.0;
    Calibration c{int(std::lround(left - (right - left) * 20 / 280)),
                  int(std::lround(left + (right - left) * 299 / 280)),
                  int(std::lround(top - (bottom - top) * 40 / 180)),
                  int(std::lround(top + (bottom - top) * 199 / 180)),
                  swap,
                  rotation};
    if (!c.valid())
      continue;
    double error = 0;
    for (int i = 0; i < 4; ++i) {
      Point p;
      mapTouch(c, rotation, raw[i].x, raw[i].y, p);
      error += std::pow(p.x - targets[i].x, 2) + std::pow(p.y - targets[i].y, 2);
    }
    if (error < best) {
      best = error;
      candidateBest = c;
    }
  }
  if (best > 4 * 12 * 12)
    return false;
  result = candidateBest;
  return true;
}
struct RgbPins {
  int red = -1, green = -1, blue = -1;
  bool activeLow = false;
};
inline bool rgbOutputPin(int pin) {
  // Other pins belong to TFT, touch, flash, USB UART, boot straps, or microSD.
  return pin == 4 || pin == 16 || pin == 17 || pin == 21 || pin == 22 || pin == 25 || pin == 26 ||
         pin == 32;
}
inline bool validRgb(const RgbPins& p) {
  if (p.red == -1 && p.green == -1 && p.blue == -1)
    return true;
  return rgbOutputPin(p.red) && rgbOutputPin(p.green) && rgbOutputPin(p.blue) && p.red != p.green &&
         p.red != p.blue && p.green != p.blue;
}
inline bool rgbEnabled(const RgbPins& p) {
  return p.red >= 0 && validRgb(p);
}
inline bool adcPin(int pin) {
  return pin == 32 || pin == 34 || pin == 35 || pin == 39;
}
struct Brightness {
  int ldrPin = -1, darkAdc = 4095, brightAdc = 0;
  bool automatic = false;
  int manualDuty = 180, minDuty = 40, maxDuty = 255;
  bool valid() const {
    return (ldrPin == -1 || adcPin(ldrPin)) && darkAdc >= 0 && darkAdc <= 4095 && brightAdc >= 0 &&
           brightAdc <= 4095 && std::abs(brightAdc - darkAdc) >= 32 && minDuty >= 1 &&
           maxDuty <= 255 && minDuty <= maxDuty && manualDuty >= minDuty && manualDuty <= maxDuty;
  }
  int target(int adc) const {
    if (!automatic || ldrPin < 0)
      return manualDuty;
    double f = std::clamp((double(adc) - darkAdc) / (brightAdc - darkAdc), 0.0, 1.0);
    return int(std::lround(minDuty + f * (maxDuty - minDuty)));
  }
};
struct Settings {
  Calibration calibration;
  int screenRotation = 3;
  RgbPins rgb;
  Brightness brightness;
  bool inverted = true, lightTheme = false;
  bool valid() const {
    if (!calibration.valid() || !landscape(screenRotation) || !validRgb(rgb) || !brightness.valid())
      return false;
    return brightness.ldrPin < 0 || !rgbEnabled(rgb) ||
           (brightness.ldrPin != rgb.red && brightness.ldrPin != rgb.green &&
            brightness.ldrPin != rgb.blue);
  }
};
enum class Phase { Boot, Ready, Editing, Running, WaitingInput, Saving, Success, Error, Stopped };
inline const char* phaseName(Phase p) {
  switch (p) {
    case Phase::Boot:
      return "boot";
    case Phase::Ready:
      return "ready";
    case Phase::Editing:
      return "editing";
    case Phase::Running:
      return "running";
    case Phase::WaitingInput:
      return "input";
    case Phase::Saving:
      return "saving";
    case Phase::Success:
      return "success";
    case Phase::Error:
      return "error";
    case Phase::Stopped:
      return "stopped";
  }
  return "unknown";
}
struct Color {
  bool red = false, green = false, blue = false;
};
inline Color phaseColor(Phase p, uint32_t elapsed) {
  bool blink = (elapsed / 400) % 2 == 0;
  switch (p) {
    case Phase::Boot:
      return {false, false, true};
    case Phase::Ready:
    case Phase::Success:
      return {false, true, false};
    case Phase::Editing:
      return {false, true, true};
    case Phase::Running:
      return {false, false, blink};
    case Phase::WaitingInput:
      return {blink, blink, false};
    case Phase::Saving:
      return {true, false, true};
    case Phase::Error:
      return {true, false, false};
    case Phase::Stopped:
      return {true, true, false};
  }
  return {};
}
inline uint32_t hashWord(uint32_t hash, int value) {
  for (int i = 0; i < 4; ++i) {
    hash ^= (uint32_t(value) >> (i * 8)) & 255;
    hash *= 16777619u;
  }
  return hash;
}
// Flat words avoid padding/uninitialized bytes in persistent settings checksums.
struct StoredSettings {
  static constexpr int Count = 24;
  int32_t words[Count]{};
  static StoredSettings encode(const Settings& s, uint32_t profile) {
    StoredSettings b;
    int32_t v[Count] = {0x4D4D4432,
                        3,
                        int32_t(profile),
                        s.screenRotation,
                        s.calibration.x0,
                        s.calibration.x1,
                        s.calibration.y0,
                        s.calibration.y1,
                        s.calibration.swapAxes,
                        s.calibration.referenceRotation,
                        s.rgb.red,
                        s.rgb.green,
                        s.rgb.blue,
                        s.rgb.activeLow,
                        s.brightness.ldrPin,
                        s.brightness.darkAdc,
                        s.brightness.brightAdc,
                        s.brightness.automatic,
                        s.brightness.manualDuty,
                        s.brightness.minDuty,
                        s.brightness.maxDuty,
                        s.inverted,
                        s.lightTheme,
                        0};
    std::copy(v, v + Count, b.words);
    uint32_t h = 2166136261u;
    for (int i = 0; i < Count - 1; ++i) h = hashWord(h, b.words[i]);
    b.words[Count - 1] = int32_t(h);
    return b;
  }
  bool decode(uint32_t profile, Settings& s) const {
    if (words[0] != 0x4D4D4432 || words[1] != 3 || uint32_t(words[2]) != profile)
      return false;
    uint32_t h = 2166136261u;
    for (int i = 0; i < Count - 1; ++i) h = hashWord(h, words[i]);
    if (h != uint32_t(words[Count - 1]))
      return false;
    for (int i : {8, 13, 17, 21, 22})
      if (words[i] != 0 && words[i] != 1)
        return false;
    Settings candidate;
    candidate.screenRotation = words[3];
    candidate.calibration = {words[4], words[5], words[6], words[7], bool(words[8]), words[9]};
    candidate.rgb = {words[10], words[11], words[12], bool(words[13])};
    candidate.brightness = {words[14], words[15], words[16], bool(words[17]),
                            words[18], words[19], words[20]};
    candidate.inverted = words[21];
    candidate.lightTheme = words[22];
    if (!candidate.valid())
      return false;
    s = candidate;
    return true;
  }
};
}  // namespace device

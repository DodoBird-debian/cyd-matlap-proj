#pragma once
#include "DeviceSupport.h"

// Edit these static fields to match your hardware. Changing them invalidates
// old NVS settings, so a previous calibration cannot silently override them.
namespace config {
inline constexpr int ScreenRotation = 3;      // 1 = old orientation, 3 = 180 degrees from it.
inline constexpr bool ScreenInverted = true;  // Corrects this panel's white/magenta inversion.
inline constexpr bool LightTheme = false;     // Dark by default; runtime menu can switch it.
inline constexpr int TouchRotation = 1;       // XPT2046 sampling rotation (0..3).
inline const device::Calibration TouchCalibration{200, 3800, 200, 3800, false, 1};
// x0,x1,y0,y1,swapAxes,reference display rotation. Endpoints may be reversed.
inline const device::RgbPins StatusRgb{-1, -1, -1, false};  // R,G,B,common-anode/active-low.
// Disabled until the GPIOs and divider are known. Use an ADC1 input, <=3.3 V.
inline const device::Brightness Backlight{-1, 300, 3500, false, 180, 40, 255};
inline constexpr uint32_t SplashMilliseconds = 2000;  // Per page, total four seconds.
inline constexpr const char* SplashTitle = "matlap interpruter";
inline constexpr const char* SplashNames[] = {"abbas fadhil", "hassan saffa", "hisham alfateh",
                                              "zaid samir", "ali yasser"};
inline device::Settings defaults() {
  return {TouchCalibration, ScreenRotation, StatusRgb, Backlight, ScreenInverted, LightTheme};
}
inline uint32_t profile() {
  auto b = device::StoredSettings::encode(defaults(), 0);
  uint32_t h = 2166136261u;
  for (int i = 3; i < device::StoredSettings::Count - 1; ++i) h = device::hashWord(h, b.words[i]);
  return device::hashWord(h, TouchRotation);
}
static_assert(ScreenRotation == 1 || ScreenRotation == 3, "UI requires landscape rotation 1 or 3");
static_assert(TouchRotation >= 0 && TouchRotation <= 3, "Invalid XPT2046 rotation");
}  // namespace config

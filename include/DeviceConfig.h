#pragma once
#include "DeviceSupport.h"

// Static fields provide first-boot defaults. Saved settings survive reboots and
// firmware updates. Editing touch calibration/rotation resets only calibration.
namespace config {
inline constexpr int ScreenRotation = 3;      // 1 = old orientation, 3 = 180 degrees from it.
inline constexpr bool ScreenInverted = true;  // Corrects this panel's white/magenta inversion.
inline constexpr bool LightTheme = false;     // Dark by default; runtime menu can switch it.
inline constexpr int TouchRotation = 1;       // XPT2046 sampling rotation (0..3).
inline const device::Calibration TouchCalibration{570, 3770, 280, 3850, true, 1};
// Raw controller X=280..3850, Y=570..3770; bounds above follow the X/Y swap.
// x0,x1,y0,y1,swapAxes,reference display rotation. Endpoints may be reversed.
inline const device::RgbPins StatusRgb{-1, -1, -1, false};  // R,G,B,common-anode/active-low.
// Disabled until the GPIOs and divider are known. Use an ADC1 input, <=3.3 V.
inline const device::Brightness Backlight{-1, 4095, 0, false, 180, 40, 255};
inline constexpr uint32_t SplashMilliseconds = 2000;  // Per page, total four seconds.
inline constexpr const char* SplashTitle = "matlap interpruter";
inline constexpr const char* SplashNames[] = {"Abbas Fadhil", "Ali Yasser", "Hisham Al-Fateh",
                                              "Hassan Safaa"};
inline constexpr unsigned SplashNameCount = sizeof(SplashNames) / sizeof(SplashNames[0]);
inline device::Settings defaults() {
  return {TouchCalibration, ScreenRotation, StatusRgb, Backlight, ScreenInverted, LightTheme};
}
// Only the touch basis invalidates calibration. GPIO, colour and brightness
// defaults must never discard unrelated user preferences on a firmware update.
inline uint32_t profile() {
  uint32_t h = 2166136261u;
  for (int v : {0x43414C31, TouchCalibration.x0, TouchCalibration.x1, TouchCalibration.y0,
                TouchCalibration.y1, int(TouchCalibration.swapAxes),
                TouchCalibration.referenceRotation, TouchRotation})
    h = device::hashWord(h, v);
  return h;
}
inline uint32_t legacyProfile() {
  auto old = defaults();
  old.brightness.darkAdc = 300;
  old.brightness.brightAdc = 3500;
  auto b = device::StoredSettings::encode(old, 0);
  uint32_t h = 2166136261u;
  for (int i = 3; i < device::StoredSettings::Count - 1; ++i) h = device::hashWord(h, b.words[i]);
  return device::hashWord(h, TouchRotation);
}
static_assert(ScreenRotation == 1 || ScreenRotation == 3, "UI requires landscape rotation 1 or 3");
static_assert(TouchRotation >= 0 && TouchRotation <= 3, "Invalid XPT2046 rotation");
}  // namespace config

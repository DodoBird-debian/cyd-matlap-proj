#pragma once
#include "DeviceSupport.h"
namespace touchtest {
// Measured controller axes BEFORE the X/Y swap, confirmed 2026-12-07.
constexpr int RawXMin = 280, RawXMax = 3850, RawYMin = 570, RawYMax = 3770;
inline device::Calibration calibration(bool swap, int reference) {
  // mapTouch swaps samples first, so its bounds must follow the same swap.
  return {swap ? RawYMin : RawXMin,
          swap ? RawYMax : RawXMax,
          swap ? RawXMin : RawYMin,
          swap ? RawXMax : RawYMax,
          swap,
          reference};
}
constexpr device::Point Targets[] = {{20, 84},   {160, 84}, {299, 84},  {20, 148}, {160, 148},
                                     {299, 148}, {20, 212}, {160, 212}, {299, 212}};
inline int nearest(int x, int y) {
  int best = 0, distance = 320 * 320 + 240 * 240;
  for (int i = 0; i < 9; ++i) {
    int dx = x - Targets[i].x, dy = y - Targets[i].y;
    int candidate = dx * dx + dy * dy;
    if (candidate < distance) {
      distance = candidate;
      best = i;
    }
  }
  return best;
}
}  // namespace touchtest

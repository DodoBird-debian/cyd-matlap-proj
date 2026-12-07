#include <cassert>
#include <cmath>
#include <iostream>

#include "TouchAccuracy.h"
int main() {
  auto swapped = touchtest::calibration(true, 1);
  assert(swapped.x0 == 570 && swapped.x1 == 3770);
  assert(swapped.y0 == 280 && swapped.y1 == 3850);
  device::Point pixel;
  assert(device::mapTouch(swapped, 3, 280, 570, pixel) && pixel.x == 319 && pixel.y == 239);
  assert(device::mapTouch(swapped, 3, 3850, 3770, pixel) && pixel.x == 0 && pixel.y == 0);
  assert(device::mapTouch(swapped, 3, 280, 3770, pixel) && pixel.x == 0 && pixel.y == 239);
  assert(device::mapTouch(swapped, 3, 3850, 570, pixel) && pixel.x == 319 && pixel.y == 0);
  int cases = 0;
  for (bool swap : {false, true})
    for (int rotation : {1, 3}) {
      auto calibration = touchtest::calibration(swap, 1);
      for (auto target : touchtest::Targets) {
        int baseX = rotation == 1 ? target.x : 319 - target.x;
        int baseY = rotation == 1 ? target.y : 239 - target.y;
        double nx = swap ? double(baseY) / 239 : double(baseX) / 319;
        double ny = swap ? double(baseX) / 319 : double(baseY) / 239;
        int rawX = int(std::lround(280 + nx * (3850 - 280)));
        int rawY = int(std::lround(570 + ny * (3770 - 570)));
        assert(device::mapTouch(calibration, rotation, rawX, rawY, pixel));
        assert(std::abs(pixel.x - target.x) <= 1 && std::abs(pixel.y - target.y) <= 1);
        assert(touchtest::nearest(pixel.x, pixel.y) == touchtest::nearest(target.x, target.y));
        ++cases;
      }
    }
  std::cout << "ACCURACY MAPPING PASSED: corrected raw ranges, swapped corners and " << cases
            << " target round trips\n";
}

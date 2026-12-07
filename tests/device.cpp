#include <cassert>
#include <cfloat>
#include <iostream>
#include <random>

#include "DeviceSupport.h"
#include "PlotMath.h"
using namespace device;
int main() {
  // A tap uses a fresh coordinate only after 50 ms of uninterrupted contact.
  TouchPress press;
  assert(!press.ready(true, 1000));
  assert(!press.ready(true, 1049));
  assert(press.ready(true, 1050));
  press.accept(1050);
  assert(!press.ready(true, 1100));  // Held contacts never register twice.
  assert(!press.ready(false, 1101));
  assert(!press.ready(true, 1110));
  assert(!press.ready(true, 1160));  // Prior 120 ms debounce remains in effect.
  assert(press.ready(true, 1170));
  press.accept(1170);
  assert(!press.ready(false, 1200));
  assert(!press.ready(true, 1300));
  assert(!press.ready(false, 1349));  // Short touches are discarded.
  assert(!press.ready(true, 1400));
  assert(!press.ready(true, 1449));
  assert(press.ready(true, 1450));
  press.reject();  // Invalid final sample starts a new window.
  assert(!press.ready(true, 1451));
  assert(!press.ready(true, 1500));
  assert(press.ready(true, 1501));
  TouchPress wrapped;
  assert(!wrapped.ready(true, UINT32_MAX - 20));
  assert(!wrapped.ready(true, 28));
  assert(wrapped.ready(true, 29));  // Settling arithmetic survives millis wrap.
  std::cout << "TOUCH SETTLING TESTS PASSED: 50 ms boundary, short/held presses, invalid samples, "
               "debounce and timer wrap\n";
  Calibration c;
  Point p;
  assert(c.valid());
  assert(mapTouch(c, 1, 200, 200, p) && p.x == 0 && p.y == 0);
  assert(mapTouch(c, 3, 200, 200, p) && p.x == 319 && p.y == 239);
  assert(mapTouch(c, 1, 3800, 3800, p) && p.x == 319 && p.y == 239);
  assert(mapTouch(c, 3, 3800, 3800, p) && p.x == 0 && p.y == 0);
  assert(!mapTouch(c, 0, 200, 200, p));
  assert(!mapTouch(c, 3, -1, 200, p));
  Calibration invalid{200, 200, 200, 3800, false, 1};
  assert(!invalid.valid());
  assert(!mapTouch(invalid, 1, 200, 200, p));
  std::mt19937 rng(73);
  std::uniform_int_distribution<int> jitter(-8, 8);
  for (bool swap : {false, true})
    for (bool reverseX : {false, true})
      for (bool reverseY : {false, true})
        for (int rot : {1, 3}) {
          Calibration original{reverseX ? 3800 : 200,
                               reverseX ? 200 : 3800,
                               reverseY ? 3800 : 200,
                               reverseY ? 200 : 3800,
                               swap,
                               rot};
          std::array<Point, 4> samples;
          int xs[] = {20, 300, 300, 20}, ys[] = {40, 40, 220, 220};
          for (int i = 0; i < 4; ++i) {
            Point q{int(std::lround(original.x0 + (original.x1 - original.x0) * xs[i] / 319.0)) +
                        jitter(rng),
                    int(std::lround(original.y0 + (original.y1 - original.y0) * ys[i] / 239.0)) +
                        jitter(rng)};
            if (swap)
              std::swap(q.x, q.y);
            samples[i] = q;
          }
          Calibration fit;
          assert(fitCalibration(samples, rot, fit));
          assert(fit.swapAxes == swap);
          for (int i = 0; i < 4; ++i) {
            assert(mapTouch(fit, rot, samples[i].x, samples[i].y, p));
            assert(std::abs(p.x - xs[i]) < 3 && std::abs(p.y - ys[i]) < 3);
          }
          for (int k = 0; k < 100; ++k) {
            int x = rng() % 4096, y = rng() % 4096;
            Point a, b;
            assert(mapTouch(fit, 1, x, y, a) && mapTouch(fit, 3, x, y, b));
            assert(a.x + b.x == 319 && a.y + b.y == 239);
          }
        }
  std::array<Point, 4> collapsed{{{2000, 2000}, {2000, 2000}, {2000, 2000}, {2000, 2000}}};
  Calibration out;
  assert(!fitCalibration(collapsed, 3, out));
  Settings s;
  assert(s.valid());
  auto stored = StoredSettings::encode(s, 123);
  Settings loaded;
  assert(stored.decode(123, loaded));
  assert(!stored.decode(124, loaded));
  for (int k = 0; k < StoredSettings::Count; ++k) {
    auto broken = stored;
    broken.words[k] ^= 1;
    assert(!broken.decode(123, loaded));
  }
  assert(validRgb({4, 16, 17, true}));
  assert(!validRgb({4, 4, 17, false}));
  assert(!validRgb({12, 16, 17, false}));
  assert(!validRgb({34, 16, 17, false}));
  assert(!validRgb({4, -1, 17, false}));
  s.rgb = {32, 16, 17, false};
  s.brightness.ldrPin = 32;
  assert(!s.valid());
  Brightness b{34, 300, 3500, true, 180, 40, 255};
  assert(b.valid());
  assert(b.target(0) == 40 && b.target(4095) == 255);
  assert(b.target(1900) == 148);
  std::swap(b.darkAdc, b.brightAdc);
  assert(b.valid());
  assert(b.target(0) == 255 && b.target(4095) == 40);
  b.ldrPin = -1;
  assert(b.valid() && b.target(0) == 180);  // Auto request is safe while waiting for a pin.
  b.automatic = false;
  assert(b.valid() && b.target(0) == 180);
  Brightness inverse{34, 4095, 0, true, 180, 40, 255};
  assert(inverse.valid() && inverse.target(0) == 255 && inverse.target(4095) == 40);
  for (int adc = 1; adc <= 4095; ++adc) assert(inverse.target(adc) <= inverse.target(adc - 1));
  Settings pending;
  pending.brightness.automatic = true;
  auto pendingBlob = StoredSettings::encode(pending, 321);
  Settings restored;
  assert(pendingBlob.decode(321, restored) && restored.brightness.automatic &&
         restored.brightness.ldrPin == -1);
  auto error = phaseColor(Phase::Error, 4000);
  assert(error.red && !error.green && !error.blue);
  assert(phaseColor(Phase::Running, 0).blue && !phaseColor(Phase::Running, 400).blue);
  for (double v : {0.0, double(FLT_MAX), -double(FLT_MAX), 1e-40}) {
    double low = v, high = v;
    expandPlotRange(low, high);
    assert(high > low && std::isfinite(high - low));
    double pixel = (v - low) / (high - low) * 320;
    assert(std::isfinite(pixel) && pixel >= 0 && pixel <= 320);
  }
  double x0 = -double(FLT_MAX), x1 = double(FLT_MAX), y0 = 0, y1 = 1;
  assert(clipLine(x0, y0, x1, y1, -1, 1, -1, 1));
  assert(std::isfinite(x0) && std::isfinite(x1) && x0 >= -1 && x1 <= 1);
  std::cout << "DEVICE TESTS PASSED: rotation, mirrored/swapped calibration, jitter, corrupt "
               "settings, pin conflicts, brightness, LED phases\n";
}

#pragma once
#include <algorithm>
#include <cmath>

namespace device {
// Input samples are floats, but ranges/clipping need doubles: subtracting
// -FLT_MAX from FLT_MAX overflows a float even though both samples are finite.
inline void expandPlotRange(double& low, double& high) {
  if (low == high) {
    double margin = std::max(1.0, std::abs(low) * 0.05);
    low -= margin;
    high += margin;
  }
}
inline bool clipLine(double& x0, double& y0, double& x1, double& y1, double xmin, double xmax,
                     double ymin, double ymax) {
  if (!std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(x1) || !std::isfinite(y1) ||
      !std::isfinite(xmin) || !std::isfinite(xmax) || !std::isfinite(ymin) ||
      !std::isfinite(ymax) || xmax <= xmin || ymax <= ymin)
    return false;
  double dx = x1 - x0, dy = y1 - y0, p[] = {-dx, dx, -dy, dy},
         q[] = {x0 - xmin, xmax - x0, y0 - ymin, ymax - y0}, lo = 0, hi = 1;
  for (int i = 0; i < 4; ++i) {
    if (p[i] == 0) {
      if (q[i] < 0)
        return false;
    } else {
      double r = q[i] / p[i];
      if (p[i] < 0)
        lo = std::max(lo, r);
      else
        hi = std::min(hi, r);
      if (lo > hi)
        return false;
    }
  }
  double ox = x0, oy = y0;
  x0 = ox + lo * dx;
  y0 = oy + lo * dy;
  x1 = ox + hi * dx;
  y1 = oy + hi * dy;
  // Roundoff after clipping must not send coordinates beyond the axes.
  x0 = std::clamp(x0, xmin, xmax);
  x1 = std::clamp(x1, xmin, xmax);
  y0 = std::clamp(y0, ymin, ymax);
  y1 = std::clamp(y1, ymin, ymax);
  return true;
}
}  // namespace device

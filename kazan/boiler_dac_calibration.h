#pragma once

#include <cmath>
#include <cstddef>

namespace boiler_dac {

// Index = HA voltage request; value = TECH displayed temperature.
// Source: meresek/dfr1071-tech-kalibracio.csv.
inline float command_voltage(float target_c) {
  constexpr float measured[] = {65, 67, 69, 71, 73, 75, 78, 80, 82, 84, 86};
  constexpr std::size_t count = sizeof(measured) / sizeof(measured[0]);
  if (!std::isfinite(target_c) || target_c < measured[0] || target_c > measured[count - 1])
    return NAN;

  for (std::size_t i = 1; i < count; ++i) {
    if (target_c <= measured[i])
      return static_cast<float>(i - 1) + (target_c - measured[i - 1]) / (measured[i] - measured[i - 1]);
  }
  return NAN;
}

}  // namespace boiler_dac

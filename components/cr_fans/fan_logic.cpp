#include "fan_logic.h"

#include <algorithm>
#include <cmath>

namespace cr_fans {
namespace logic {

float gap_at(int position, const Gaps &g) { return g.base + g.increase * static_cast<float>(position - 1); }

float follower_step(float duty_pct, float actual_rpm, float target_rpm, const StepTuning &t) {
  const float err = target_rpm - actual_rpm;
  if (std::fabs(err) <= t.deadband_rpm)
    return duty_pct;
  const float step = std::clamp(err * t.gain_pct_per_rpm, -t.max_step_pct, t.max_step_pct);
  return std::clamp(duty_pct + step, 0.0f, 100.0f);
}

float map_percent(float pct, float min_duty) {
  if (pct <= 0.0f)
    return 0.0f;
  if (min_duty <= 0.0f)
    return std::min(pct, 100.0f);
  const float p = std::clamp(pct, 1.0f, 100.0f);
  return min_duty + (p - 1.0f) * (100.0f - min_duty) / 99.0f;
}

float sanitize_rpm(float raw, float previous) {
  if (std::isnan(raw) || raw < 0.0f)
    return 0.0f;
  if (raw > kMaxPlausibleRpm)
    return previous;
  return raw;
}

uint8_t present_mask(const RpmArray &rpm, float threshold_rpm) {
  uint8_t mask = 0;
  for (int i = 0; i < kMaxFans; i++) {
    if (rpm[i] >= threshold_rpm)
      mask |= static_cast<uint8_t>(1u << i);
  }
  return mask;
}

std::vector<uint8_t> rank_by_rpm(const RpmArray &rpm, uint8_t mask) {
  std::vector<uint8_t> out;
  for (int i = 0; i < kMaxFans; i++) {
    if (mask & (1u << i))
      out.push_back(static_cast<uint8_t>(i));
  }
  std::stable_sort(out.begin(), out.end(), [&](uint8_t a, uint8_t b) { return rpm[a] > rpm[b]; });
  return out;
}

BootAction decide_boot(bool saved_valid, uint8_t saved_mask, uint8_t now_mask) {
  if (!saved_valid || (now_mask & ~saved_mask))
    return BootAction::Calibrate;
  return BootAction::UseSaved;
}

}  // namespace logic
}  // namespace cr_fans

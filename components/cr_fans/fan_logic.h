#pragma once
// Pure fan maths for the CR-box fan controller. No ESPHome dependencies.
#include <array>
#include <cstdint>
#include <vector>

namespace cr_fans {
namespace logic {

constexpr int kMaxFans = 4;
constexpr float kMaxPlausibleRpm = 5000.0f;

using RpmArray = std::array<float, kMaxFans>;
using DutyArray = std::array<float, kMaxFans>;  // percent, 0-100

struct Gaps {
  float base = 75.0f;
  float increase = 25.0f;
};

struct StepTuning {
  float deadband_rpm = 15.0f;
  float gain_pct_per_rpm = 0.02f;
  float max_step_pct = 2.0f;
};

// RPM gap for a follower position; position 1 = gap between 1st and 2nd fan.
float gap_at(int position, const Gaps &g);

// One proportional duty adjustment (percent) towards target_rpm, clamped to [0, 100].
float follower_step(float duty_pct, float actual_rpm, float target_rpm, const StepTuning &t);

// NaN or negative -> 0 (stopped); implausibly high -> previous; otherwise raw.
float sanitize_rpm(float raw, float previous);

// Bit i set if rpm[i] >= threshold_rpm.
uint8_t present_mask(const RpmArray &rpm, float threshold_rpm);

// Channels in mask, fastest first; ties broken by lower channel index.
std::vector<uint8_t> rank_by_rpm(const RpmArray &rpm, uint8_t mask);

// Fan duty for HA percent pct on a fan whose lowest reliable duty is min_duty:
// 0 -> 0 (off); (0, 1] -> min_duty; 1-100 spread linearly over min_duty-100.
// min_duty 0 (unknown, or the fan never stops) passes pct straight through.
float map_percent(float pct, float min_duty);

enum class BootAction { UseSaved, Calibrate };

// Calibrate if nothing valid is saved or a fan is present that was not saved.
BootAction decide_boot(bool saved_valid, uint8_t saved_mask, uint8_t now_mask);

}  // namespace logic
}  // namespace cr_fans

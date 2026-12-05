#pragma once
// Pure boot / calibration / control state machine for the CR-box fan controller.
// No ESPHome dependencies; driven by update(millis(), rpm) from the component loop.
#include <cstdint>
#include <optional>

#include "fan_logic.h"

namespace cr_fans {
namespace logic {

enum class State : uint8_t { Booting, Calibrating, Running };

// POD, persisted as-is.
struct Ranking {
  uint8_t order[kMaxFans];
  uint8_t count;
  uint8_t mask;
};

struct Timing {
  uint32_t spinup_ms = 10000;
  uint32_t average_ms = 5000;
  uint32_t tick_ms = 2000;
  float presence_rpm = 200.0f;
};

class Supervisor {
 public:
  explicit Supervisor(Timing timing = {}, StepTuning tuning = {});

  void begin(uint32_t now_ms, std::optional<Ranking> saved);
  void set_percent(float pct);
  void set_gaps(Gaps g) { gaps_ = g; }
  void request_calibration(uint32_t now_ms);  // no-op while Calibrating
  void update(uint32_t now_ms, const RpmArray &rpm);

  const DutyArray &duties() const { return duties_; }
  float presence_rpm() const { return timing_.presence_rpm; }
  State state() const { return state_; }
  const Ranking &ranking() const { return ranking_; }
  // True exactly once after a calibration that found at least one fan.
  bool take_ranking_to_save(Ranking *out);

 private:
  void set_all_duties(float v);
  void start_calibration(uint32_t now_ms);
  void update_booting(uint32_t now_ms, const RpmArray &rpm);
  void update_calibrating(uint32_t now_ms, const RpmArray &rpm);
  void update_running(uint32_t now_ms, const RpmArray &rpm);

  Timing timing_;
  StepTuning tuning_;
  Gaps gaps_;
  float percent_ = 0.0f;
  State state_ = State::Booting;
  DutyArray duties_{};
  Ranking ranking_{};
  bool saved_valid_ = false;
  uint32_t phase_start_ms_ = 0;  // begin / calibration start
  uint32_t last_tick_ms_ = 0;
  RpmArray sum_{};
  uint32_t samples_ = 0;
  bool save_pending_ = false;
};

}  // namespace logic
}  // namespace cr_fans

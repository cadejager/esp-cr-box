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
  uint8_t min_duty[kMaxFans];  // lowest duty (%) the fan reliably starts at; 0 = none/unknown
};

struct Timing {
  uint32_t spinup_ms = 10000;
  uint32_t average_ms = 5000;
  uint32_t tick_ms = 2000;
  float presence_rpm = 200.0f;
  // Minimum-duty search (after ranking): stop the fans, then raise duty 1 % per step
  // until each fan starts.
  uint32_t stop_timeout_ms = 30000;  // still >= presence_rpm after this: never stops, min 0
  uint32_t search_step_ms = 3000;
  float spin_rpm = 50.0f;            // above this the fan is turning (also the live
                                     // "spinning" test while running)
  float search_cap_pct = 50.0f;      // stop searching here; unstarted fans get the fallback
  float fallback_min_pct = 12.0f;    // fallback when no other fan's minimum was found
  float min_margin_pct = 1.0f;       // added to the starting duty found
};

class Supervisor {
 public:
  explicit Supervisor(Timing timing = {}, StepTuning tuning = {});

  void begin(uint32_t now_ms, std::optional<Ranking> saved);
  void set_percent(float pct);
  void set_gaps(Gaps g) { gaps_ = g; }
  const Gaps &gaps() const { return gaps_; }
  void request_calibration(uint32_t now_ms);  // no-op while Calibrating
  void update(uint32_t now_ms, const RpmArray &rpm);

  const DutyArray &duties() const { return duties_; }
  float spin_rpm() const { return timing_.spin_rpm; }
  // Channels whose minimum the last calibration could not measure (coasting at the
  // stop timeout, or never started by the cap). They got a fallback minimum: the
  // highest one measured for another fan, else fallback_min_pct.
  uint8_t fallback_channels() const { return fallback_mask_; }
  State state() const { return state_; }
  const Ranking &ranking() const { return ranking_; }
  // True exactly once after a calibration that found at least one fan.
  bool take_ranking_to_save(Ranking *out);

 private:
  enum class CalPhase : uint8_t { Rank, Stop, Search };

  void set_run_duties();           // every channel to map_percent(percent_, its minimum)
  float run_duty(int ch) const;
  float floor_duty(int ch) const;  // lowest duty allowed while running
  void set_search_duties();        // every channel still searching to search_duty_
  void finish_calibration(uint32_t now_ms);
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
  CalPhase cal_phase_ = CalPhase::Rank;
  uint8_t search_pending_ = 0;  // channels whose minimum is not found yet
  uint8_t fallback_mask_ = 0;
  float search_duty_ = 0.0f;
  bool save_pending_ = false;
};

}  // namespace logic
}  // namespace cr_fans

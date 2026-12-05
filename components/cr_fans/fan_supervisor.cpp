#include "fan_supervisor.h"

#include <algorithm>

namespace cr_fans {
namespace logic {

Supervisor::Supervisor(Timing timing, StepTuning tuning) : timing_(timing), tuning_(tuning) {}

void Supervisor::set_all_duties(float v) { duties_.fill(v); }

void Supervisor::begin(uint32_t now_ms, std::optional<Ranking> saved) {
  ranking_ = Ranking{};
  saved_valid_ = false;
  if (saved && saved->count <= kMaxFans) {
    ranking_ = *saved;
    saved_valid_ = true;
  }
  save_pending_ = false;
  state_ = State::Booting;
  phase_start_ms_ = now_ms;
  set_all_duties(percent_);
}

void Supervisor::set_percent(float pct) {
  if (pct == percent_)
    return;  // re-sent identical value: keep followers where they are
  percent_ = pct;
  if (state_ != State::Calibrating)
    set_all_duties(percent_);
}

void Supervisor::start_calibration(uint32_t now_ms) {
  state_ = State::Calibrating;
  phase_start_ms_ = now_ms;
  sum_.fill(0.0f);
  samples_ = 0;
  set_all_duties(100.0f);
}

void Supervisor::request_calibration(uint32_t now_ms) {
  if (state_ != State::Calibrating)
    start_calibration(now_ms);
}

bool Supervisor::take_ranking_to_save(Ranking *out) {
  if (!save_pending_)
    return false;
  save_pending_ = false;
  *out = ranking_;
  return true;
}

void Supervisor::update(uint32_t now_ms, const RpmArray &rpm) {
  switch (state_) {
    case State::Booting: update_booting(now_ms, rpm); break;
    case State::Calibrating: update_calibrating(now_ms, rpm); break;
    case State::Running: update_running(now_ms, rpm); break;
  }
}

void Supervisor::update_booting(uint32_t now_ms, const RpmArray &rpm) {
  if (now_ms - phase_start_ms_ < timing_.spinup_ms)
    return;
  const uint8_t now_mask = present_mask(rpm, timing_.presence_rpm);
  if (decide_boot(saved_valid_, ranking_.mask, now_mask) == BootAction::UseSaved) {
    state_ = State::Running;
    last_tick_ms_ = now_ms;
    set_all_duties(percent_);
  } else {
    start_calibration(now_ms);
  }
}

void Supervisor::update_calibrating(uint32_t now_ms, const RpmArray &rpm) {
  const uint32_t elapsed = now_ms - phase_start_ms_;
  if (elapsed < timing_.spinup_ms)
    return;
  if (elapsed - timing_.spinup_ms < timing_.average_ms) {
    for (int i = 0; i < kMaxFans; i++)
      sum_[i] += rpm[i];
    samples_++;
    return;
  }
  RpmArray avg{};
  if (samples_ > 0)
    for (int i = 0; i < kMaxFans; i++)
      avg[i] = sum_[i] / static_cast<float>(samples_);
  const uint8_t mask = present_mask(avg, timing_.presence_rpm);
  const std::vector<uint8_t> order = rank_by_rpm(avg, mask);
  ranking_ = Ranking{};
  for (uint8_t ch : order)
    ranking_.order[ranking_.count++] = ch;
  ranking_.mask = mask;
  saved_valid_ = true;
  save_pending_ = ranking_.count >= 1;
  state_ = State::Running;
  last_tick_ms_ = now_ms;
  set_all_duties(percent_);
}

void Supervisor::update_running(uint32_t now_ms, const RpmArray &rpm) {
  if (now_ms - last_tick_ms_ < timing_.tick_ms)
    return;
  last_tick_ms_ = now_ms;

  bool in_ranking[kMaxFans] = {};
  bool have_ref = false;
  float ref = 0.0f;
  int pos = 0;
  for (int k = 0; k < ranking_.count; k++) {
    const uint8_t ch = ranking_.order[k];
    if (ch >= kMaxFans)
      continue;
    in_ranking[ch] = true;
    if (!have_ref)
      duties_[ch] = percent_;
    else if (rpm[ch] >= timing_.presence_rpm)
      duties_[ch] = follower_step(duties_[ch], rpm[ch], ref - gap_at(pos, gaps_), tuning_);
    else
      duties_[ch] = std::min(duties_[ch], percent_);  // silent tach: hold, never above P
    if (rpm[ch] >= timing_.presence_rpm) {
      ref = rpm[ch];
      have_ref = true;
      pos++;
    }
  }
  for (int i = 0; i < kMaxFans; i++)
    if (!in_ranking[i])
      duties_[i] = percent_;
}

}  // namespace logic
}  // namespace cr_fans

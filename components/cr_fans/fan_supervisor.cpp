#include "fan_supervisor.h"

#include <algorithm>

namespace cr_fans {
namespace logic {

Supervisor::Supervisor(Timing timing, StepTuning tuning) : timing_(timing), tuning_(tuning) {}

void Supervisor::set_all_duties(float v) { duties_.fill(v); }

float Supervisor::run_duty(int ch) const { return map_percent(percent_, ranking_.min_duty[ch]); }

float Supervisor::floor_duty(int ch) const { return percent_ > 0.0f ? ranking_.min_duty[ch] : 0.0f; }

void Supervisor::set_run_duties() {
  for (int i = 0; i < kMaxFans; i++)
    duties_[i] = run_duty(i);
}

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
  set_run_duties();
}

void Supervisor::set_percent(float pct) {
  if (pct == percent_)
    return;  // re-sent identical value: keep followers where they are
  percent_ = pct;
  if (state_ != State::Calibrating)
    set_run_duties();
}

void Supervisor::start_calibration(uint32_t now_ms) {
  state_ = State::Calibrating;
  cal_phase_ = CalPhase::Rank;
  fallback_mask_ = 0;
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
    set_run_duties();
  } else {
    start_calibration(now_ms);
  }
}

void Supervisor::update_calibrating(uint32_t now_ms, const RpmArray &rpm) {
  const uint32_t elapsed = now_ms - phase_start_ms_;
  switch (cal_phase_) {
    case CalPhase::Rank: {
      // Everything at 100 %: spin up, average, rank fastest first.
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
      if (ranking_.count == 0) {
        finish_calibration(now_ms);
        return;
      }
      cal_phase_ = CalPhase::Stop;
      phase_start_ms_ = now_ms;
      set_all_duties(0.0f);
      return;
    }
    case CalPhase::Stop: {
      // 0 %: wait for every present fan to stop (or time out).
      uint8_t turning = 0;
      uint8_t fast = 0;
      for (int i = 0; i < kMaxFans; i++) {
        if (!(ranking_.mask & (1u << i)))
          continue;
        if (rpm[i] >= timing_.spin_rpm)
          turning |= static_cast<uint8_t>(1u << i);
        if (rpm[i] >= timing_.presence_rpm)
          fast |= static_cast<uint8_t>(1u << i);
      }
      if (turning != 0 && elapsed < timing_.stop_timeout_ms)
        return;
      // Clearly spinning at 0 %: never stops, no minimum (stays 0). Turning slowly
      // (coasting, windmilling, noisy tach): unknown, gets the fallback.
      fallback_mask_ |= turning & static_cast<uint8_t>(~fast);
      search_pending_ = ranking_.mask & static_cast<uint8_t>(~turning);
      search_duty_ = 1.0f;
      for (int i = 0; i < kMaxFans; i++)
        if (search_pending_ & (1u << i))
          duties_[i] = search_duty_;
      cal_phase_ = CalPhase::Search;
      phase_start_ms_ = now_ms;
      if (search_pending_ == 0)
        finish_calibration(now_ms);
      return;
    }
    case CalPhase::Search: {
      // Raise each stopped fan 1 % per step; the first duty it starts at (+ margin) is its minimum.
      if (elapsed < timing_.search_step_ms)
        return;
      phase_start_ms_ = now_ms;
      for (int i = 0; i < kMaxFans; i++) {
        if (!(search_pending_ & (1u << i)) || rpm[i] < timing_.spin_rpm)
          continue;
        ranking_.min_duty[i] = static_cast<uint8_t>(std::min(100.0f, search_duty_ + timing_.min_margin_pct));
        search_pending_ &= static_cast<uint8_t>(~(1u << i));
      }
      if (search_pending_ != 0 && search_duty_ >= timing_.search_cap_pct) {
        fallback_mask_ |= search_pending_;  // never started (or lost): unknown
        search_pending_ = 0;
      }
      if (search_pending_ == 0) {
        finish_calibration(now_ms);
        return;
      }
      search_duty_ += 1.0f;
      for (int i = 0; i < kMaxFans; i++)
        if (search_pending_ & (1u << i))
          duties_[i] = search_duty_;
      return;
    }
  }
}

void Supervisor::finish_calibration(uint32_t now_ms) {
  if (fallback_mask_ != 0) {
    uint8_t fallback = 0;
    for (int i = 0; i < kMaxFans; i++)
      if ((ranking_.mask & (1u << i)) && !(fallback_mask_ & (1u << i)))
        fallback = std::max(fallback, ranking_.min_duty[i]);
    if (fallback == 0)
      fallback = static_cast<uint8_t>(timing_.fallback_min_pct);
    for (int i = 0; i < kMaxFans; i++)
      if (fallback_mask_ & (1u << i))
        ranking_.min_duty[i] = fallback;
  }
  saved_valid_ = true;
  save_pending_ = ranking_.count >= 1;
  state_ = State::Running;
  last_tick_ms_ = now_ms;
  set_run_duties();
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
      duties_[ch] = run_duty(ch);
    else if (rpm[ch] >= timing_.spin_rpm)
      duties_[ch] = follower_step(duties_[ch], rpm[ch], ref - gap_at(pos, gaps_), tuning_);
    else
      duties_[ch] = std::min(duties_[ch], run_duty(ch));  // silent tach: hold, never above P
    // While on, never below the fan's minimum, even if that breaks the gap.
    duties_[ch] = std::max(duties_[ch], floor_duty(ch));
    if (rpm[ch] >= timing_.spin_rpm) {
      ref = rpm[ch];
      have_ref = true;
      pos++;
    }
  }
  for (int i = 0; i < kMaxFans; i++)
    if (!in_ranking[i])
      duties_[i] = run_duty(i);
}

}  // namespace logic
}  // namespace cr_fans

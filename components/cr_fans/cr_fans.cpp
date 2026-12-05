#include "cr_fans.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>

#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome {
namespace cr_fans {

static const char *const TAG = "cr_fans";

static const char *state_name(logic::State s) {
  switch (s) {
    case logic::State::Booting: return "Booting";
    case logic::State::Calibrating: return "Calibrating";
    case logic::State::Running: return "Running";
  }
  return "Unknown";
}

static bool same_ranking(const logic::Ranking &a, const logic::Ranking &b) {
  if (a.count != b.count || a.mask != b.mask)
    return false;
  for (uint8_t i = 0; i < a.count && i < logic::kMaxFans; i++)
    if (a.order[i] != b.order[i])
      return false;
  for (int i = 0; i < logic::kMaxFans; i++)
    if (a.min_duty[i] != b.min_duty[i])
      return false;
  return true;
}

void CrFans::add_fan(output::FloatOutput *out, sensor::Sensor *rpm, sensor::Sensor *rank, sensor::Sensor *duty) {
  if (channel_count_ >= logic::kMaxFans)
    return;
  Channel &c = channels_[channel_count_++];
  c.output = out;
  c.rpm = rpm;
  c.rank = rank;
  c.duty = duty;
}

void CrFans::setup() {
  pref_ = global_preferences->make_preference<logic::Ranking>(fnv1_hash("cr_fans_ranking_v2"));  // v2: adds per-fan minimum duty
  std::optional<logic::Ranking> saved;
  logic::Ranking loaded{};
  if (pref_.load(&loaded) && loaded.count >= 1 && loaded.count <= logic::kMaxFans) {
    for (uint8_t &m : loaded.min_duty)
      m = std::min<uint8_t>(m, 100);
    saved = loaded;
  }
  supervisor_.begin(millis(), saved);
  if (saved) {
    log_ranking_("Loaded saved ranking");
  } else {
    ESP_LOGI(TAG, "No valid saved ranking");
  }
  last_state_ = supervisor_.state();
  ESP_LOGI(TAG, "State: %s", state_name(last_state_));
  write_duties_();
}

void CrFans::loop() {
  logic::RpmArray rpm{};
  for (uint8_t i = 0; i < channel_count_; i++) {
    Channel &c = channels_[i];
    c.last_rpm = logic::sanitize_rpm(c.rpm->state, c.last_rpm);
    rpm[i] = c.last_rpm;
  }
  supervisor_.update(millis(), rpm);

  const logic::State s = supervisor_.state();
  if (s != last_state_) {
    ESP_LOGI(TAG, "State: %s -> %s", state_name(last_state_), state_name(s));
    last_state_ = s;
  }

  write_duties_();

  logic::Ranking to_save;
  if (supervisor_.take_ranking_to_save(&to_save)) {
    pref_.save(&to_save);
    global_preferences->sync();
    ESP_LOGI(TAG, "Saved new ranking");
    for (uint8_t i = 0; i < channel_count_; i++)
      if (supervisor_.fallback_channels() & (1u << i))
        ESP_LOGW(TAG, "Fan %u: minimum not measured (still turning at 0%% or never started); using fallback %u%%",
                 static_cast<unsigned>(i + 1), static_cast<unsigned>(to_save.min_duty[i]));
  }

  publish_ranking_();

  const uint32_t now = millis();
  publish_fan_rpm_(now);

  // Bring-up aid: one DEBUG line every 5 s with each fan's duty and RPM.
  if (now - last_status_log_ms_ >= 5000) {
    last_status_log_ms_ = now;
    char buf[160];
    size_t n = 0;
    const logic::DutyArray &duties = supervisor_.duties();
    for (uint8_t i = 0; i < channel_count_ && n < sizeof(buf); i++)
      n += snprintf(buf + n, sizeof(buf) - n, "%sF%u %.0f%% %.0frpm", i ? " | " : "", static_cast<unsigned>(i + 1), duties[i],
                    channels_[i].last_rpm);
    ESP_LOGD(TAG, "%s", buf);
  }
}

void CrFans::write_duties_() {
  const logic::DutyArray &duties = supervisor_.duties();
  for (uint8_t i = 0; i < channel_count_; i++) {
    Channel &c = channels_[i];
    if (duties[i] == c.written_duty)
      continue;
    c.written_duty = duties[i];
    c.output->set_level(duties[i] / 100.0f);
    // PWM sensor: rounded to 0.1 %, published only when that changes.
    const float shown = std::round(duties[i] * 10.0f) / 10.0f;
    if (c.duty != nullptr && shown != c.published_duty) {
      c.published_duty = shown;
      c.duty->publish_state(shown);
    }
  }
}

void CrFans::publish_ranking_() {
  const logic::Ranking &r = supervisor_.ranking();
  if (!ranking_published_ || !same_ranking(r, published_ranking_)) {
    ranking_published_ = true;
    published_ranking_ = r;
    log_ranking_("Ranking");
  }

  // Rank is unavailable (NaN) for a channel that is not ranked or is not spinning now.
  uint8_t detected = 0;
  for (uint8_t i = 0; i < channel_count_; i++) {
    Channel &c = channels_[i];
    uint8_t rank = 0;  // 0 = unavailable
    if (c.last_rpm >= supervisor_.spin_rpm())
      for (uint8_t k = 0; k < r.count && k < logic::kMaxFans; k++)
        if (r.order[k] == i)
          rank = k + 1;
    if (rank != 0)
      detected++;
    if (c.rank != nullptr && rank != c.published_rank) {
      c.published_rank = rank;
      c.rank->publish_state(rank != 0 ? static_cast<float>(rank) : NAN);
    }
  }
  if (fans_detected_sensor_ != nullptr && detected != published_detected_) {
    published_detected_ = detected;
    fans_detected_sensor_->publish_state(detected);
  }
}

// "Fan RPM": the fastest fan's RPM, published at most once a second and only on change.
void CrFans::publish_fan_rpm_(uint32_t now) {
  if (fan_rpm_sensor_ == nullptr || now - last_fan_rpm_ms_ < 1000)
    return;
  last_fan_rpm_ms_ = now;
  float fastest = 0.0f;
  for (uint8_t i = 0; i < channel_count_; i++)
    fastest = std::max(fastest, channels_[i].last_rpm);
  fastest = std::round(fastest);
  if (fastest == published_fan_rpm_)
    return;
  published_fan_rpm_ = fastest;
  fan_rpm_sensor_->publish_state(fastest);
}

void CrFans::log_ranking_(const char *prefix) const {
  const logic::Ranking &r = supervisor_.ranking();
  char buf[96] = "";
  size_t len = 0;
  for (uint8_t k = 0; k < r.count && k < logic::kMaxFans && len < sizeof(buf); k++)
    len += snprintf(buf + len, sizeof(buf) - len, "%sFan %u (min %u%%)", k ? " > " : "",
                    static_cast<unsigned>(r.order[k] + 1), static_cast<unsigned>(r.min_duty[r.order[k]]));
  ESP_LOGI(TAG, "%s: %u fan(s) [%s] mask 0x%X", prefix, static_cast<unsigned>(r.count), r.count ? buf : "none",
           static_cast<unsigned>(r.mask));
}

void CrFans::set_percent(float pct) {
  if (std::isnan(pct))
    pct = 0.0f;
  supervisor_.set_percent(clamp(pct, 0.0f, 100.0f));
}

void CrFans::set_gaps(float base, float increase) {
  logic::Gaps gaps = supervisor_.gaps();
  if (!std::isnan(base))
    gaps.base = base;
  if (!std::isnan(increase))
    gaps.increase = increase;
  supervisor_.set_gaps(gaps);
}

void CrFans::recalibrate() {
  ESP_LOGI(TAG, "Recalibration requested");
  supervisor_.request_calibration(millis());
}

void CrFans::dump_config() {
  ESP_LOGCONFIG(TAG, "CR fans:");
  ESP_LOGCONFIG(TAG, "  Channels: %u", static_cast<unsigned>(channel_count_));
  const logic::Gaps &gaps = supervisor_.gaps();
  ESP_LOGCONFIG(TAG, "  Gap: %.0f RPM, increase: %.0f RPM", gaps.base, gaps.increase);
  ESP_LOGCONFIG(TAG, "  State: %s", state_name(supervisor_.state()));
  for (uint8_t i = 0; i < channel_count_; i++) {
    LOG_SENSOR("  ", "Rank", channels_[i].rank);
    LOG_SENSOR("  ", "Duty", channels_[i].duty);
  }
  LOG_SENSOR("  ", "Fans detected", fans_detected_sensor_);
  LOG_SENSOR("  ", "Fan RPM", fan_rpm_sensor_);
}

}  // namespace cr_fans
}  // namespace esphome

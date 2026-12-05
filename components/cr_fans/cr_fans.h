#pragma once
// ESPHome glue around the hardware-free fan supervisor (fan_supervisor.h).
#include <cstdint>

#include "esphome/components/output/float_output.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"

#include "fan_supervisor.h"

namespace esphome {
namespace cr_fans {

namespace logic = ::cr_fans::logic;

class CrFans : public Component {
 public:
  // Called from codegen, once per configured fan (1-4), in channel order.
  void add_fan(output::FloatOutput *out, sensor::Sensor *rpm, sensor::Sensor *rank, sensor::Sensor *duty);
  void set_fans_detected_sensor(sensor::Sensor *s) { fans_detected_sensor_ = s; }
  void set_fan_rpm_sensor(sensor::Sensor *s) { fan_rpm_sensor_ = s; }

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  // Public API for YAML lambdas.
  void set_percent(float pct);
  // NaN leaves that value unchanged (e.g. the other number has not restored yet).
  void set_gaps(float base, float increase);
  void recalibrate();
  logic::State state() const { return supervisor_.state(); }
  uint8_t fans_detected() const { return supervisor_.ranking().count; }

 protected:
  struct Channel {
    output::FloatOutput *output{nullptr};
    sensor::Sensor *rpm{nullptr};
    sensor::Sensor *rank{nullptr};
    sensor::Sensor *duty{nullptr};
    float last_rpm{0.0f};
    float written_duty{-1.0f};  // percent; -1 forces the first write
    float published_duty{-1.0f};
    int16_t published_rank{-1};  // 0 = unavailable; -1 forces the first publish
  };

  void write_duties_();
  void publish_ranking_();
  void publish_fan_rpm_(uint32_t now);
  void log_ranking_(const char *prefix) const;

  Channel channels_[logic::kMaxFans];
  uint8_t channel_count_{0};
  sensor::Sensor *fans_detected_sensor_{nullptr};
  sensor::Sensor *fan_rpm_sensor_{nullptr};
  float published_fan_rpm_{-1.0f};
  uint32_t last_fan_rpm_ms_{0};

  logic::Supervisor supervisor_;
  logic::Gaps gaps_;
  ESPPreferenceObject pref_;
  logic::State last_state_{logic::State::Booting};
  uint32_t last_status_log_ms_{0};
  logic::Ranking published_ranking_{};
  bool ranking_published_{false};
  int16_t published_detected_{-1};
};

}  // namespace cr_fans
}  // namespace esphome

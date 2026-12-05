#include <cmath>

#include "check.h"
#include "fan_logic.h"

using namespace cr_fans::logic;

TEST(gap_at_defaults) {
  Gaps g;  // 75 / 25
  CHECK_NEAR(gap_at(1, g), 75, 1e-3);
  CHECK_NEAR(gap_at(2, g), 100, 1e-3);
  CHECK_NEAR(gap_at(3, g), 125, 1e-3);
  CHECK_NEAR(gap_at(2, Gaps{100, 25}), 125, 1e-3);
  CHECK_NEAR(gap_at(3, Gaps{75, 0}), 75, 1e-3);
}
TEST(follower_step_deadband) {
  StepTuning t;
  CHECK_NEAR(follower_step(40, 1010, 1000, t), 40, 1e-3);   // within 15 RPM: no change
}
TEST(follower_step_direction_and_cap) {
  StepTuning t;
  CHECK_NEAR(follower_step(40, 1050, 1000, t), 39, 1e-3);   // 50 RPM fast -> -1 %
  CHECK_NEAR(follower_step(40, 900, 1000, t), 42, 1e-3);    // 100 RPM slow -> +2 % (cap)
  CHECK_NEAR(follower_step(40, 500, 1000, t), 42, 1e-3);    // capped at 2 %
}
TEST(follower_step_clamps) {
  StepTuning t;
  CHECK_NEAR(follower_step(1, 900, 500, t), 0, 1e-3);
  CHECK_NEAR(follower_step(99, 500, 900, t), 100, 1e-3);
}
TEST(sanitize_rpm_rejects_junk) {
  CHECK_NEAR(sanitize_rpm(NAN, 800), 0, 1e-3);      // no reading yet / timed out = stopped
  CHECK_NEAR(sanitize_rpm(-5, 800), 0, 1e-3);
  CHECK_NEAR(sanitize_rpm(9000, 800), 800, 1e-3);   // glitch: keep previous
  CHECK_NEAR(sanitize_rpm(1200, 800), 1200, 1e-3);
}
TEST(present_mask_threshold) {
  CHECK(present_mask({1500, 0, 199, 200}, 200) == 0b1001);
}
TEST(rank_by_rpm_orders_and_skips_absent) {
  auto r = rank_by_rpm({1480, 1510, 0, 1490}, 0b1011);
  CHECK(r == (std::vector<uint8_t>{1, 3, 0}));
  CHECK(rank_by_rpm({1500, 1500, 0, 0}, 0b0011) == (std::vector<uint8_t>{0, 1}));
  CHECK(rank_by_rpm({0, 0, 0, 0}, 0).empty());
}
TEST(decide_boot_rules) {
  CHECK(decide_boot(false, 0, 0b0011) == BootAction::Calibrate);
  CHECK(decide_boot(true, 0b0011, 0b0011) == BootAction::UseSaved);
  CHECK(decide_boot(true, 0b0011, 0b0001) == BootAction::UseSaved);   // missing fan
  CHECK(decide_boot(true, 0b0011, 0b0000) == BootAction::UseSaved);   // all stopped at 0 %
  CHECK(decide_boot(true, 0b0011, 0b0111) == BootAction::Calibrate);  // fan added
}
TEST(map_percent_spreads_1_to_100_over_min_to_100) {
  CHECK_NEAR(map_percent(0, 20), 0, 1e-3);        // off stays off
  CHECK_NEAR(map_percent(1, 20), 20, 1e-3);       // 1 % = the fan's minimum
  CHECK_NEAR(map_percent(100, 20), 100, 1e-3);
  CHECK_NEAR(map_percent(50.5f, 20), 60, 1e-3);   // linear in between
  CHECK_NEAR(map_percent(0.5f, 20), 20, 1e-3);    // any "on" value floors at the minimum
  CHECK_NEAR(map_percent(30, 0), 30, 1e-3);       // no minimum known: pass through
}

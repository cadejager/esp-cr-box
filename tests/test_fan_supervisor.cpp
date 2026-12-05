#include <optional>

#include "check.h"
#include "fan_supervisor.h"

using namespace cr_fans::logic;

static void run(Supervisor &s, uint32_t from_ms, uint32_t to_ms, const RpmArray &rpm) {
  for (uint32_t t = from_ms; t <= to_ms; t += 100)
    s.update(t, rpm);
}

static Supervisor running_with(std::initializer_list<uint8_t> order, float pct) {
  Ranking r{};
  for (uint8_t ch : order) {
    r.order[r.count++] = ch;
    r.mask |= static_cast<uint8_t>(1u << ch);
  }
  RpmArray rpm{};
  for (uint8_t ch : order)
    rpm[ch] = 600;
  Supervisor s;
  s.set_percent(pct);
  s.begin(0, r);
  run(s, 0, 10100, rpm);
  return s;
}

TEST(no_saved_ranking_calibrates_and_ranks) {
  Supervisor s; s.set_percent(30); s.begin(0, std::nullopt);
  run(s, 0, 10000, {600, 620, 0, 0});           // boot spin-up
  CHECK(s.state() == State::Calibrating);
  CHECK_NEAR(s.duties()[0], 100, 1e-3);
  run(s, 10000, 25100, {1480, 1510, 0, 0});     // calibration spin-up + average
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().count == 2 && s.ranking().order[0] == 1 && s.ranking().order[1] == 0);
  Ranking saved; CHECK(s.take_ranking_to_save(&saved)); CHECK(!s.take_ranking_to_save(&saved));
  CHECK_NEAR(s.duties()[1], 30, 1e-3);
}
TEST(saved_ranking_skips_calibration_and_missing_fan_keeps_it) {
  Supervisor s; s.set_percent(30);
  s.begin(0, Ranking{{1, 0, 0, 0}, 2, 0b0011});
  run(s, 0, 10100, {0, 700, 0, 0});              // fan 0 missing
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().mask == 0b0011);
  Ranking r; CHECK(!s.take_ranking_to_save(&r));
}
TEST(added_fan_triggers_calibration) {
  Supervisor s; s.set_percent(30);
  s.begin(0, Ranking{{0, 0, 0, 0}, 1, 0b0001});
  run(s, 0, 10100, {700, 690, 0, 0});
  CHECK(s.state() == State::Calibrating);
}
TEST(follower_steps_toward_leader_minus_gap) {
  Supervisor s = running_with({1, 0}, 50);
  run(s, 20000, 22100, {800, 1000, 0, 0});       // target for fan 0 = 1000 - 75 = 925
  CHECK(s.duties()[0] > 50);
  CHECK_NEAR(s.duties()[1], 50, 1e-3);           // leader open-loop
}
TEST(stalled_leader_followers_chain_past_it) {
  Supervisor s = running_with({1, 0, 3}, 50);
  run(s, 20000, 22100, {900, 0, 0, 980});        // leader (1) unplugged
  CHECK_NEAR(s.duties()[0], 50, 1e-3);           // fan 0 is effectively the leader
  CHECK(s.duties()[3] < 50);                     // fan 3 chases 900 - 75
}
TEST(leader_stopped_at_zero_percent_followers_zero) {
  Supervisor s = running_with({1, 0}, 0);
  run(s, 20000, 22100, {0, 0, 0, 0});
  CHECK_NEAR(s.duties()[0], 0, 1e-3);
}
TEST(percent_change_during_calibration_applies_after) {
  Supervisor s; s.set_percent(30); s.begin(0, std::nullopt);
  run(s, 0, 12000, {600, 620, 0, 0});
  s.set_percent(80);
  CHECK_NEAR(s.duties()[0], 100, 1e-3);
  run(s, 12000, 25100, {1480, 1510, 0, 0});
  CHECK_NEAR(s.duties()[1], 80, 1e-3);
}
TEST(recalibrate_while_calibrating_ignored) {
  Supervisor s; s.begin(0, std::nullopt);
  run(s, 0, 12000, {600, 620, 0, 0});
  s.request_calibration(12000);
  run(s, 12000, 25100, {1480, 1510, 0, 0});
  CHECK(s.state() == State::Running);           // didn't restart the 15 s
}
TEST(gap_change_retargets_without_reset) {
  Supervisor s = running_with({1, 0}, 50);
  run(s, 20000, 22100, {925, 1000, 0, 0});       // on target: unchanged
  float before = s.duties()[0];
  s.set_gaps(Gaps{150, 25});
  run(s, 22100, 24200, {925, 1000, 0, 0});       // now target 850 -> step down <= 2 %
  CHECK(s.duties()[0] < before && s.duties()[0] >= before - 4.0f);
}
TEST(zero_fans_found_runs_empty_and_saves_nothing) {
  Supervisor s; s.set_percent(40); s.begin(0, std::nullopt);
  run(s, 0, 25100, {0, 0, 0, 0});
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().count == 0);
  Ranking r; CHECK(!s.take_ranking_to_save(&r));
  CHECK_NEAR(s.duties()[0], 40, 1e-3);
}
TEST(request_calibration_while_running_starts_immediately) {
  Supervisor s = running_with({1, 0}, 50);
  s.request_calibration(10200);
  CHECK(s.state() == State::Calibrating);
  CHECK_NEAR(s.duties()[1], 100, 1e-3);
  run(s, 10200, 25300, {1480, 1510, 0, 0});
  CHECK(s.state() == State::Running);
}
TEST(set_percent_while_running_resets_followers) {
  Supervisor s = running_with({1, 0}, 50);
  run(s, 20000, 22100, {800, 1000, 0, 0});
  CHECK(s.duties()[0] > 50);
  s.set_percent(60);
  CHECK_NEAR(s.duties()[0], 60, 1e-3);
  CHECK_NEAR(s.duties()[1], 60, 1e-3);
}
TEST(set_same_percent_while_running_keeps_followers) {
  Supervisor s = running_with({1, 0}, 50);
  run(s, 20000, 22100, {800, 1000, 0, 0});
  const float before = s.duties()[0];
  CHECK(before > 50);
  s.set_percent(50);
  CHECK_NEAR(s.duties()[0], before, 1e-6);
}
TEST(silent_follower_never_exceeds_percent) {
  Supervisor s = running_with({1, 0}, 50);
  for (uint32_t t = 20000; t <= 80000; t += 100) {
    s.update(t, {0, 1000, 0, 0});                // fan 0 tach reads 0, leader spinning
    CHECK(s.duties()[0] <= 50.0f + 1e-3f);
  }
  CHECK_NEAR(s.duties()[1], 50, 1e-3);
}

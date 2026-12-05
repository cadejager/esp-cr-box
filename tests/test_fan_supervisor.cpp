#include <array>
#include <optional>

#include "check.h"
#include "fan_supervisor.h"

using namespace cr_fans::logic;

static void run(Supervisor &s, uint32_t from_ms, uint32_t to_ms, const RpmArray &rpm) {
  for (uint32_t t = from_ms; t <= to_ms; t += 100)
    s.update(t, rpm);
}


// Simulated fans: fan i spins at scale[i] * duty RPM once duty >= start[i] %, else 0.
struct FanSim {
  std::array<float, kMaxFans> start{};
  std::array<float, kMaxFans> scale{};
  RpmArray rpm(const DutyArray &d) const {
    RpmArray r{};
    for (int i = 0; i < kMaxFans; i++)
      r[i] = (scale[i] > 0 && d[i] > 0 && d[i] >= start[i]) ? scale[i] * d[i] : 0.0f;
    return r;
  }
};
static void run_sim(Supervisor &s, uint32_t from_ms, uint32_t to_ms, const FanSim &sim) {
  for (uint32_t t = from_ms; t <= to_ms; t += 100)
    s.update(t, sim.rpm(s.duties()));
}
// Fan 0 starts at 12 %, fan 1 (the faster one) at 8 %; fans 2-3 absent.
static const FanSim kTwoFans{{12, 8, 0, 0}, {14.8f, 15.1f, 0, 0}};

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
  run_sim(s, 0, 10000, kTwoFans);                 // boot spin-up
  CHECK(s.state() == State::Calibrating);
  CHECK_NEAR(s.duties()[0], 100, 1e-3);
  run_sim(s, 10000, 120000, kTwoFans);            // rank, then min search
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().count == 2 && s.ranking().order[0] == 1 && s.ranking().order[1] == 0);
  Ranking saved; CHECK(s.take_ranking_to_save(&saved)); CHECK(!s.take_ranking_to_save(&saved));
  CHECK_NEAR(s.duties()[1], 9 + 29.0f * 91.0f / 99.0f, 1e-3);  // leader: 30 % mapped over its 9 % minimum
}
TEST(saved_ranking_skips_calibration_and_missing_fan_keeps_it) {
  Supervisor s; s.set_percent(30);
  s.begin(0, Ranking{{1, 0, 0, 0}, 2, 0b0011, {}});
  run(s, 0, 10100, {0, 700, 0, 0});              // fan 0 missing
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().mask == 0b0011);
  Ranking r; CHECK(!s.take_ranking_to_save(&r));
}
TEST(added_fan_triggers_calibration) {
  Supervisor s; s.set_percent(30);
  s.begin(0, Ranking{{0, 0, 0, 0}, 1, 0b0001, {}});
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
  run_sim(s, 0, 12000, kTwoFans);
  s.set_percent(80);
  CHECK_NEAR(s.duties()[0], 100, 1e-3);
  run_sim(s, 12000, 120000, kTwoFans);
  CHECK(s.state() == State::Running);
  CHECK_NEAR(s.duties()[1], 9 + 79.0f * 91.0f / 99.0f, 1e-3);
}
TEST(recalibrate_while_calibrating_ignored) {
  Supervisor s; s.begin(0, std::nullopt);
  run_sim(s, 0, 12000, kTwoFans);
  s.request_calibration(12000);
  run_sim(s, 12000, 25100, kTwoFans);
  CHECK(s.duties()[0] < 100);                    // ranking ended at 25 s: the 15 s didn't restart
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
  run_sim(s, 10200, 130000, kTwoFans);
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
TEST(calibration_finds_each_fans_lowest_starting_duty) {
  Supervisor s; s.set_percent(30); s.begin(0, std::nullopt);
  run_sim(s, 0, 120000, kTwoFans);
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().count == 2 && s.ranking().order[0] == 1);
  CHECK(s.ranking().min_duty[0] == 13);           // started at 12 %, +1 % margin
  CHECK(s.ranking().min_duty[1] == 9);
  CHECK(s.ranking().min_duty[2] == 0 && s.ranking().min_duty[3] == 0);
  Ranking saved; CHECK(s.take_ranking_to_save(&saved));
  CHECK(saved.min_duty[0] == 13 && saved.min_duty[1] == 9);
}
TEST(min_search_stays_calibrating_until_done) {
  Supervisor s; s.set_percent(30); s.begin(0, std::nullopt);
  run_sim(s, 0, 30000, kTwoFans);                 // ranking done, now searching
  CHECK(s.state() == State::Calibrating);
  CHECK(s.duties()[0] < 20 && s.duties()[1] < 20);
}
TEST(fan_that_never_starts_by_the_cap_gets_fallback) {
  Supervisor s; s.begin(0, std::nullopt); s.set_percent(30);
  FanSim sim{{70, 8, 0, 0}, {14.8f, 15.1f, 0, 0}};
  // Spins only at >= 70 %: present at 100 % calibration, never starts during the search.
  run_sim(s, 0, 400000, sim);
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().min_duty[0] == 9);              // fallback: fan 1's minimum
  CHECK(s.fallback_channels() == 0b0001);
}
TEST(fan_that_never_stops_gets_no_minimum) {
  Supervisor s; s.set_percent(30); s.begin(0, std::nullopt);
  run(s, 0, 10000, {600, 620, 0, 0});             // boot
  run(s, 10000, 25100, {1480, 1510, 0, 0});       // rank
  run(s, 25100, 120000, {200, 210, 0, 0});        // still turning at 0 %
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().min_duty[0] == 0 && s.ranking().min_duty[1] == 0);
}
TEST(one_percent_runs_every_fan_at_its_minimum_even_if_gap_breaks) {
  Ranking r{{1, 0, 0, 0}, 2, 0b0011, {13, 9, 0, 0}};
  Supervisor s; s.set_percent(1); s.begin(0, r);
  CHECK_NEAR(s.duties()[1], 9, 1e-3);             // leader at its own minimum
  CHECK_NEAR(s.duties()[0], 13, 1e-3);
  // Follower is far above its target (needs to slow down) but must not drop below 13 %.
  for (uint32_t t = 0; t <= 120000; t += 100) {
    s.update(t, {300, 250, 0, 0});
    CHECK(s.duties()[0] >= 13.0f - 1e-3f);
  }
  CHECK(s.state() == State::Running);
  CHECK_NEAR(s.duties()[1], 9, 1e-3);
}
TEST(percent_maps_through_each_fans_minimum) {
  Ranking r{{1, 0, 0, 0}, 2, 0b0011, {13, 9, 0, 0}};
  Supervisor s; s.set_percent(100); s.begin(0, r);
  CHECK_NEAR(s.duties()[0], 100, 1e-3);
  s.set_percent(0);
  CHECK_NEAR(s.duties()[0], 0, 1e-3);             // off still means 0 %
  CHECK_NEAR(s.duties()[1], 0, 1e-3);
  s.set_percent(50.5f);
  CHECK_NEAR(s.duties()[1], 9 + 49.5f * 91.0f / 99.0f, 1e-3);
  CHECK_NEAR(s.duties()[2], 50.5f, 1e-3);         // unranked channel: pass through
}
TEST(off_lets_followers_reach_zero) {
  Ranking r{{1, 0, 0, 0}, 2, 0b0011, {13, 9, 0, 0}};
  Supervisor s; s.set_percent(0); s.begin(0, r);
  run(s, 0, 30000, {0, 0, 0, 0});
  CHECK_NEAR(s.duties()[0], 0, 1e-3);
  CHECK_NEAR(s.duties()[1], 0, 1e-3);
}
// Review I-1: a fan still turning slowly at the stop timeout is not "never stops".
TEST(slow_coasting_fan_at_stop_timeout_gets_fallback_minimum) {
  Supervisor s; s.set_percent(30); s.begin(0, std::nullopt);
  run(s, 0, 10000, {600, 620, 0, 0});
  run(s, 10000, 25100, {1480, 1510, 0, 0});        // rank
  run(s, 25100, 56000, {60, 0, 0, 0});              // fan 0 windmills at 60 RPM past the timeout
  // Fan 1 then starts at 8 % during the search.
  FanSim sim{{9, 8, 0, 0}, {14.8f, 15.1f, 0, 0}};
  run_sim(s, 56000, 200000, sim);
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().min_duty[1] == 9);
  CHECK(s.ranking().min_duty[0] == 9);              // fallback: highest minimum found
  CHECK(s.fallback_channels() == 0b0001);
}
TEST(fallback_is_12_percent_when_no_minimum_was_found) {
  Supervisor s; s.set_percent(30); s.begin(0, std::nullopt);
  run(s, 0, 10000, {600, 0, 0, 0});
  run(s, 10000, 25100, {1480, 0, 0, 0});            // only fan 0
  run(s, 25100, 200000, {60, 0, 0, 0});             // coasts past the timeout
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().min_duty[0] == 12);
}
// Review M-1: a fan lost mid-search gets the fallback, not the 50 % cap.
TEST(fan_lost_mid_search_gets_fallback_not_cap) {
  Supervisor s; s.set_percent(30); s.begin(0, std::nullopt);
  run_sim(s, 0, 25100, kTwoFans);                   // ranked both
  FanSim lost{{0, 8, 0, 0}, {0, 15.1f, 0, 0}};      // fan 0 unplugged
  run_sim(s, 25100, 400000, lost);
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().min_duty[1] == 9);
  CHECK(s.ranking().min_duty[0] == 9);
  CHECK(s.fallback_channels() == 0b0001);
}
TEST(mixed_stopped_and_never_stopping_fans) {
  Supervisor s; s.set_percent(30); s.begin(0, std::nullopt);
  run(s, 0, 10000, {600, 620, 0, 0});
  run(s, 10000, 25100, {1480, 1510, 0, 0});
  // Fan 0 keeps spinning fast at 0 % (never stops); fan 1 stops, starts at 8 %.
  for (uint32_t t = 25100; t <= 200000; t += 100) {
    const DutyArray &d = s.duties();
    s.update(t, {400, d[1] >= 8 ? 15.1f * d[1] : 0.0f, 0, 0});
  }
  CHECK(s.state() == State::Running);
  CHECK(s.ranking().min_duty[0] == 0);
  CHECK(s.ranking().min_duty[1] == 9);
  CHECK(s.fallback_channels() == 0);
}
TEST(recalibrate_during_search_is_ignored) {
  Supervisor s; s.set_percent(30); s.begin(0, std::nullopt);
  run_sim(s, 0, 30000, kTwoFans);                   // in the search
  const float d0 = s.duties()[0];
  s.request_calibration(30000);
  CHECK(s.state() == State::Calibrating);
  CHECK_NEAR(s.duties()[0], d0, 1e-3);              // not thrown back to 100 %
  run_sim(s, 30000, 120000, kTwoFans);
  CHECK(s.ranking().min_duty[0] == 13);
}
TEST(silent_tach_follower_still_held_at_minimum) {
  Ranking r{{1, 0, 0, 0}, 2, 0b0011, {13, 9, 0, 0}};
  Supervisor s; s.set_percent(1); s.begin(0, r);
  for (uint32_t t = 0; t <= 60000; t += 100) {
    s.update(t, {0, 400, 0, 0});                    // fan 0 tach silent
    CHECK(s.duties()[0] >= 13.0f - 1e-3f);
  }
}
// Review M-3: at its minimum a fan may read under the 200 RPM presence threshold; it
// must still count as spinning (follower reference) while running.
TEST(slow_fan_at_minimum_still_counts_as_spinning) {
  Ranking r{{1, 0, 3, 0}, 3, 0b1011, {10, 10, 0, 10}};
  Supervisor s; s.set_percent(50); s.begin(0, r);
  const float start = s.duties()[3];
  run(s, 0, 10100, {300, 300, 0, 300});             // boot presence check passes
  // Fan 0 runs at 150 RPM (under the 200 RPM presence threshold). Fan 3 must chase
  // 150 - 100 = 50 (step down), not the leader's 190 - 75 = 115 (step up).
  run(s, 10100, 16000, {150, 190, 0, 90});
  CHECK(s.duties()[3] < start);
}

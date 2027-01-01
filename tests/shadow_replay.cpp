#include "../kazan/boiler_shadow.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace boiler_shadow;

struct Point {
  int minute;
  float gas;
  float water;
};

[[noreturn]] void trace_error(const char *path) {
  std::fprintf(stderr, "Cannot read replay data: %s\n", path);
  std::exit(EXIT_FAILURE);
}

template <typename Observe>
void replay_csv(const char *path, Controller &controller, const Parameters &config, Observe observe) {
  auto *file = std::fopen(path, "r");
  if (!file) trace_error(path);
  char line[128];
  if (!std::fgets(line, sizeof(line), file)) trace_error(path);
  line[std::strcspn(line, "\r\n")] = '\0';
  if (std::strcmp(line, "elapsed_min,flue_gas_c,water_c") != 0) trace_error(path);

  Point previous{};
  unsigned count = 0;
  while (std::fgets(line, sizeof(line), file)) {
    Point point{};
    char extra;
    if (std::sscanf(line, "%d,%f,%f %c", &point.minute, &point.gas, &point.water, &extra) != 3 ||
        point.minute < 0 || point.minute > 10000 || !std::isfinite(point.gas) ||
        !std::isfinite(point.water) || (count && point.minute <= previous.minute)) trace_error(path);
    if (count) {
      for (int s = previous.minute * 60; s < point.minute * 60; s += 10) {
        const float fraction = float(s - previous.minute * 60) / ((point.minute - previous.minute) * 60);
        if (s % 20 == 0) controller.update_water(previous.water + fraction * (point.water - previous.water), s * 1000u);
        controller.update_flue(previous.gas + fraction * (point.gas - previous.gas), s * 1000u);
        observe(s, controller.evaluate(s * 1000u, config));
      }
    }
    previous = point;
    ++count;
  }
  if (std::ferror(file) || count < 2) trace_error(path);
  std::fclose(file);
}

// Approximate points read from the evening HA screenshot, in elapsed minutes.
// Linear interpolation tests the visible shape only. It cannot restore raw samples.
void replay_chart() {
  Controller c;
  const Parameters cfg{85,70,8,4,195,50000,120000};
  bool first = false, reload_clear = false, last = false;
  replay_csv("meresek/ket-esti-eges-1000050966.csv", c, cfg, [&](int s, Decision) {
    if (s == 125*60) first = c.fading();
    if (s == 242*60) reload_clear = !c.fading();
    if (s == 510*60) last = c.fading();
  });
  assert(first && reload_clear && last);
}

// December 3, minutes since midnight. Water is the TECH readback in this image.
// The reported fan command is deliberately excluded from the detector inputs.
void replay_december_3() {
  Controller c;
  const Parameters cfg{85,70,8,4,195,50000,120000};
  auto previous = BurnTrend::Observing;
  replay_csv("meresek/december-03-1000050967.csv", c, cfg, [&](int s, Decision decision) {
    if (previous != c.burn_trend()) {
      std::printf("Dec 3 %02d:%02d trend=%s candidate=%.0f reason=%s\n",
        s/3600, s/60%60, burn_trend_name(c.burn_trend()), decision.requested, reason_name(decision.reason));
      previous = c.burn_trend();
    }
    if (s < 435*60 || s == 735*60 || s == 840*60 || s == 1309*60)
      assert(!c.fading());
    // The small temperature gap does not clear confirmed cooling before the
    // rebound; once the flue nears the water, burn-out sustain takes over.
    if (s >= 1040*60 && s < 1300*60)
      assert(c.burn_trend() == BurnTrend::Cooling && (decision.requested == decision.floor ||
          (decision.reason == Reason::BurnoutSustain && c.flue() - c.water() <= cfg.burnout_flue_gap + 15)));
    if (s == 680*60 || s == 930*60) assert(c.fading());
    if ((s >= 483*60 && s < 500*60) || (s >= 809*60 && s < 826*60) ||
        (s >= 1410*60 && s < 1413*60)) assert(!c.fading());
    if (s == 930*60) assert(c.burn_trend() == BurnTrend::Cooling);
  });
}

// November 30 evening. Minutes since 19:00, approximated from the HA screenshot.
// The puffer's heat uptake is not measured by this trace.
void replay_november_30() {
  Controller c;
  const Parameters cfg{85,70,8,4,195,50000,120000};
  bool suspended_before_rebound = false;
  auto previous = BurnTrend::Observing;
  replay_csv("meresek/november-30-puffer-1000050968.csv", c, cfg, [&](int s, Decision decision) {
    if (previous != c.burn_trend()) {
      std::printf("Nov 30 %02d:%02d trend=%s candidate=%.0f reason=%s\n",
        (19+s/3600)%24, s/60%60, burn_trend_name(c.burn_trend()), decision.requested,
        reason_name(decision.reason));
      previous = c.burn_trend();
    }
    if (s == 110*60) suspended_before_rebound = c.burn_trend() == BurnTrend::NearSetpoint;
    assert(!c.fading());
  });
  assert(suspended_before_rebound && c.burn_trend() == BurnTrend::Observing);
}

// November 28–30 HA view, elapsed minutes from 15:20. The screenshot does not
// show which calendar day this segment is on. The owner identified both reloads.
void replay_two_observed_reloads() {
  constexpr int before_second_reload = 217;
  constexpr int after_second_reload = 226;
  constexpr int fan_off = 282;
  const Parameters cfg{85,70,8,4,195,50000,120000};
  Controller c;
  int final_fade = -1, final_both_cooling = -1;
  bool marked_before = false, cleared_after = false;
  float previous_request = cfg.base;
  replay_csv("meresek/ket-rakodas-1000050969.csv", c, cfg, [&](int s, Decision decision) {
    if (s == before_second_reload*60) marked_before = c.fading();
    if (s == after_second_reload*60) cleared_after = !c.fading();
    if (c.burn_trend() == BurnTrend::Suspected) {
      assert(decision.reason == Reason::CoolingHold);
      assert(decision.requested == previous_request);
    }
    if (c.burn_trend() == BurnTrend::Cooling && decision.floor < cfg.base)
      assert(decision.requested < cfg.base);
    previous_request = decision.requested;
    if (s > after_second_reload*60 && c.fading() && final_fade == -1) final_fade = s;
    if (s > after_second_reload*60 && c.burn_trend() == BurnTrend::Cooling && final_both_cooling == -1)
      final_both_cooling = s;
  });
  assert(marked_before && cleared_after && final_fade > 0 && final_fade < fan_off*60);
  assert(final_both_cooling > final_fade && final_both_cooling < fan_off*60);
  std::printf("Two observed reloads: second reload clears the flag; final flag %d min before fan-off.\n",
    (fan_off*60-final_fade)/60);
  std::printf("Both temperatures are cooling %d min before fan-off.\n",
    (fan_off*60-final_both_cooling)/60);
}

void replay_december_4_5() {
  Controller c;
  const Parameters cfg{85,70,8,4,195,50000,120000};
  auto previous = BurnTrend::Observing;
  bool first_cooling = false, rebound_clear = false, second_cooling = false;
  bool first_reduction = false, second_reduction = false;
  replay_csv("meresek/december-04-05-elonezet.csv", c, cfg, [&](int s, Decision decision) {
    if (previous != c.burn_trend()) {
      std::printf("Dec 4-5 +%d min trend=%s candidate=%.0f reason=%s\n",
        s/60, burn_trend_name(c.burn_trend()), decision.requested, reason_name(decision.reason));
      previous = c.burn_trend();
    }
    if (s == 180*60) first_cooling = c.fading();
    if (s == 245*60) rebound_clear = !c.fading();
    if (s == 420*60) second_cooling = c.fading();
    if (c.burn_trend() == BurnTrend::Suspected)
      assert(decision.reason == Reason::CoolingHold && decision.requested == cfg.base);
    if (decision.reason == Reason::CoolingLower) {
      assert(c.burn_trend() == BurnTrend::Cooling);
      if (s < 230*60) first_reduction = true;
      if (s > 235*60) second_reduction = true;
    }
  });
  assert(first_cooling && rebound_clear && second_cooling && first_reduction && second_reduction);
}

void check_near_setpoint_hysteresis() {
  Controller c;
  const Parameters cfg{85,70,8,4,195,50000,120000};
  c.update_flue(180, 0);
  c.update_water(81, 0);
  c.evaluate(0, cfg);
  assert(c.burn_trend() == BurnTrend::NearSetpoint);
  c.update_water(80.5f, 1000);
  c.evaluate(1000, cfg);
  assert(c.burn_trend() == BurnTrend::NearSetpoint);
  c.update_water(80, 2000);
  c.evaluate(2000, cfg);
  assert(c.burn_trend() == BurnTrend::Observing);
}

void check_sigma_taper_cooling_is_not_fade_and_recovers() {
  const Parameters config{85,70,8,4,195,50000,120000};
  Controller controller;
  bool saw_raise = false;
  Decision final{};
  for (int seconds = 0; seconds <= 1800; ++seconds) {
    const auto now = static_cast<uint32_t>(seconds) * 1000;
    const float flue = std::clamp(210.0f - (seconds - 600) * 0.04f, 182.0f, 210.0f);
    if (seconds % 10 == 0) controller.update_flue(flue, now);
    if (seconds % 20 == 0) controller.update_water(74.0f, now);
    const auto decision = controller.evaluate(now, config);
    assert(!controller.fading());
    saw_raise |= decision.reason == Reason::Raise;
    final = decision;
  }
  // Raising stops once Sigma is asked for full output again.
  assert(saw_raise && final.requested - 74.0f >= config.sigma_full_fan_delta);
}

void check_real_fade_at_full_sigma_demand() {
  Parameters config{85,70,20,1.5f,195,2000000,120000,65,8};
  Controller controller;
  bool saw_confirmed_fade = false, saw_sustain = false;
  for (int seconds = 0; seconds <= 1700; ++seconds) {
    const auto now = static_cast<uint32_t>(seconds) * 1000;
    const float flue = seconds < 300 ? 200.0f : std::max(80.0f, 200.0f - (seconds - 300) * 0.1f);
    const float water = seconds < 300 ? 74.0f : std::max(65.0f, 74.0f - (seconds - 300) * 0.006f);
    if (seconds % 10 == 0) controller.update_flue(flue, now);
    if (seconds % 20 == 0) controller.update_water(water, now);
    const auto decision = controller.evaluate(now, config);
    if (controller.burn_trend() == BurnTrend::Cooling) {
      saw_confirmed_fade = true;
      if (decision.reason == Reason::BurnoutSustain) {
        saw_sustain = true;
        assert(decision.requested < controller.water());
        continue;
      }
      assert(decision.reason == Reason::CoolingLower || decision.reason == Reason::CoolingHold);
      assert(decision.requested - controller.water() >= config.sigma_full_fan_delta - 1);
    }
  }
  assert(saw_confirmed_fade && saw_sustain);
}

void check_flue_target_change_restarts_dwell() {
  Parameters config{85,70,8,4,195,50000,120000};
  Controller controller;
  for (uint32_t seconds = 0; seconds <= 210; ++seconds) {
    const uint32_t now = seconds * 1000;
    if (seconds % 20 == 0) controller.update_water(73, now);
    if (seconds % 10 == 0) controller.update_flue(220, now);
    if (seconds == 160) config.flue_target = 200;
    const auto decision = controller.evaluate(now, config);
    assert(decision.requested == (seconds < 210 ? 85 : 84));
  }
}

void check_trend_threshold_tracks_flue_target() {
  int observed[4] = {-1, -1, -1, -1};
  const float targets[] = {170, 185, 195, 205};
  for (int i = 0; i < 4; ++i) {
    const Parameters config{85,70,8,4,targets[i],50000,120000};
    Controller controller;
    for (int seconds = 0; seconds <= 1800; ++seconds) {
      const uint32_t now = static_cast<uint32_t>(seconds) * 1000;
      const float flue = seconds < 300 ? 220 : std::max(155.0f, 220 - (seconds - 300) * 0.05f);
      if (seconds % 20 == 0) controller.update_water(73, now);
      if (seconds % 10 == 0) controller.update_flue(flue, now);
      controller.evaluate(now, config);
      if (observed[i] < 0 && controller.burn_trend() == BurnTrend::FlueFalling)
        observed[i] = seconds;
    }
    assert(observed[i] >= 0);
  }
  assert(observed[0] > observed[1] && observed[1] > observed[2]);
  assert(observed[2] == observed[3]);
}

void check_selected_esp_defaults() {
  const Parameters config{85,70,15,1.5f,195,40000,120000};
  Controller c;
  for (uint32_t seconds = 0; seconds <= 230; ++seconds) {
    const uint32_t now = seconds * 1000;
    if (seconds % 20 == 0) c.update_water(76, now);
    if (seconds % 10 == 0) c.update_flue(220, now);
    const auto d = c.evaluate(now, config);
    assert(d.floor == 78);
    if (seconds == 159) assert(d.requested == 85);
    if (seconds == 160) assert(d.requested == 84 && d.reason == Reason::Lower);
    if (seconds == 199) assert(d.requested == 84);
    if (seconds == 200) assert(d.requested == 83 && d.reason == Reason::Lower);
  }
}

void check_max_setpoint_change_caps_live_request() {
  Parameters config{85,70,15,1.5f,195,40000,120000,65,8};
  Controller controller;
  for (uint32_t seconds = 0; seconds <= 220; ++seconds) {
    const uint32_t now = seconds * 1000;
    if (seconds % 20 == 0) controller.update_water(76, now);
    if (seconds % 10 == 0) controller.update_flue(220, now);
    if (seconds == 180) config.base = 82;
    if (seconds == 200) config.base = 86;
    const auto decision = controller.evaluate(now, config);
    if (seconds < 180) assert(decision.requested <= 85);
    if (seconds == 180) assert(decision.requested == 82);
    if (seconds >= 200) assert(decision.requested <= 86);
  }
}

void check_fractional_water_allowance_change() {
  Parameters config{85,70,8,1,195,50000,120000};
  Controller controller;
  for (uint32_t seconds = 0; seconds <= 601; ++seconds) {
    const uint32_t now = seconds * 1000;
    if (seconds % 20 == 0) controller.update_water(76.75f, now);
    if (seconds % 10 == 0) controller.update_flue(220, now);
    if (seconds == 600) config.water_allowance = 1.2f;
    if (seconds == 601) config.water_allowance = 1.3f;
    const auto decision = controller.evaluate(now, config);
    if (seconds == 600) assert(decision.requested == 78 && decision.floor == 78);
    if (seconds == 601) {
      assert(decision.reason == Reason::WaterFloorRaise);
      assert(decision.requested == 79 && decision.floor == 79);
    }
  }
}

void check_one_degree_above_water() {
  const Parameters config{85,70,15,1,195,50000,120000};
  Controller c;
  for (uint32_t seconds = 0; seconds <= 1300; ++seconds) {
    const uint32_t now = seconds * 1000;
    if (seconds % 20 == 0) c.update_water(seconds < 1200 ? 70.0f : 71.0f, now);
    if (seconds % 10 == 0) c.update_flue(220, now);
    const auto decision = c.evaluate(now, config);
    if (seconds == 1199) {
      assert(decision.requested == 71);
      assert(decision.floor == 71);
    }
    if (seconds == 1200) {
      assert(decision.reason == Reason::WaterFloorRaise);
      assert(decision.requested == 72);
      assert(decision.floor == 72);
    }
  }
}

void check_observed_voltage_points() {
  assert(std::fabs(observed_voltage(68) - 1.31f) < 0.0001f);
  assert(std::fabs(observed_voltage(72) - 3.23f) < 0.0001f);
  assert(std::fabs(observed_voltage(75) - 4.55f) < 0.0001f);
  for (const float unmeasured : {65.0f, 70.0f, 71.0f, 73.0f, 74.0f, 76.0f, 77.0f, 80.0f, 85.0f})
    assert(std::isnan(observed_voltage(unmeasured)));
}

void check_observation_continues_after_water_floor_raise() {
  Parameters config{85,70,8,1,195,50000,120000};
  Controller c;
  for (uint32_t seconds = 0; seconds <= 1000; ++seconds) {
    const uint32_t now = seconds * 1000;
    if (seconds % 20 == 0) c.update_water(seconds >= 600 && seconds < 700 ? 79 : 76.75f, now);
    if (seconds % 10 == 0) c.update_flue(220, now);
    const auto d = c.evaluate(now, config);
    if (seconds == 600) assert(d.reason == Reason::WaterFloorRaise && d.requested == 80);
    if (seconds > 600) assert(d.reason != Reason::Qualifying);
    if (seconds == 700) assert(d.reason == Reason::Lower && d.requested == 79);
  }
}

void check_cooling_continues_below_70() {
  const Parameters config{85,70,20,1.5f,195,40000,120000,65};
  Controller c;
  bool held_below_70 = false, returned_after_rebound = false;
  bool stepped_at_dwell = false;
  uint32_t last_lower = 0;
  for (uint32_t seconds = 0; seconds <= 4000; ++seconds) {
    const uint32_t now = seconds * 1000;
    const float water = seconds < 600 ? 74 : std::max(64.0f, 74 - (seconds - 600) * 0.004f);
    float flue = seconds < 600 ? 220 : std::max(100.0f, 220 - (seconds - 600) * 0.06f);
    if (seconds >= 3500) flue = 150;
    if (seconds % 20 == 0) c.update_water(water, now);
    if (seconds % 10 == 0) c.update_flue(flue, now);
    const auto d = c.evaluate(now, config);
    if (d.reason == Reason::CoolingLower) {
      assert(c.burn_trend() == BurnTrend::Cooling);
      if (last_lower) {
        assert(now - last_lower >= config.dwell_ms);
        stepped_at_dwell |= now - last_lower == config.dwell_ms;
      }
      last_lower = now;
    }
    if (water < 69.8f && seconds < 3500 && d.requested < 85) held_below_70 = true;
    // A 50 °C flue jump after the fade is a new load and returns the full setpoint.
    if (seconds > 3500 && d.requested == 85) returned_after_rebound = true;
    if (std::isfinite(d.floor) && d.floor < 85) assert(d.requested >= d.floor);
  }
  assert(stepped_at_dwell && held_below_70 && returned_after_rebound);
}

void check_cooling_restarts_after_low_rebound() {
  const Parameters config{85,70,20,1.5f,195,40000,120000,65};
  for (const bool confirmed : {false, true}) {
    Controller c;
    for (uint32_t s = 0; s <= 1440; ++s) {
      const auto now = s * 1000;
      const float flue = s < 180 ? 195 : s < 780 ? std::max(120.0f, 195 - (s - 180) * 0.15f) :
          s < 900 ? 128 : 128 - (s - 900) * 0.04f;
      const float water = s < 400 ? 78 : s < 720 ? 77 : s < 1200 ? (confirmed ? 76 : 77) :
          s < 1320 ? 75 : 74;
      if (s % 10 == 0) c.update_flue(flue, now);
      if (s % 20 == 0) c.update_water(water, now);
      const auto d = c.evaluate(now, config);
      if (s == 770) {
        assert(c.burn_trend() == (confirmed ? BurnTrend::Cooling : BurnTrend::Suspected));
        assert(d.requested == (confirmed ? 83 : 85));
      }
      if (s == 840) {
        // A small rebound ends the fade; a confirmed fade keeps a low request
        // and follows the water down to the floor.
        assert(c.burn_trend() == BurnTrend::Observing);
        if (confirmed) assert(d.requested <= 83 && (d.reason == Reason::FadeHold || d.reason == Reason::FadeLower));
        else assert(d.requested == 85 && d.reason == Reason::Phase);
      }
      if (s < 840) continue;
      assert(c.flue() < 150);
      if (!confirmed) {
        assert(c.burn_trend() == BurnTrend::Observing && d.requested == 85);
        continue;
      }
      if (s == 1140) assert(c.burn_trend() == BurnTrend::FlueFalling);
      if (c.burn_trend() != BurnTrend::Cooling) assert(d.requested <= 83 && d.requested >= d.floor);
      // Following the water keeps lowering without a second confirmation.
      if (s == 1440) assert(d.requested <= 81);
    }
  }
}

void check_cooling_survives_small_temperature_gap() {
  const Parameters config{85,70,8,4,195,50000,120000};
  Controller c;
  bool kept_after_convergence = false;
  for (uint32_t seconds = 0; seconds <= 4200; ++seconds) {
    const uint32_t now = seconds * 1000;
    const float water = seconds < 600 ? 74 : std::max(60.0f, 74 - (seconds - 600) * 0.005f);
    const float flue = seconds < 600 ? 220 : std::max(65.0f, 220 - (seconds - 600) * 0.07f);
    if (seconds % 20 == 0) c.update_water(water, now);
    if (seconds % 10 == 0) c.update_flue(flue, now);
    const auto d = c.evaluate(now, config);
    if (seconds > 3000 && c.flue() - water < 8 && c.fading() && d.requested < 85)
      kept_after_convergence = true;
  }
  assert(kept_after_convergence);
}

void check_twenty_degree_reduction() {
  const Parameters config{85,70,20,1.5f,195,40000,120000,65};
  Controller c;
  bool reached_65 = false;
  for (uint32_t seconds = 0; seconds <= 4000; ++seconds) {
    const uint32_t now = seconds * 1000;
    const float water = seconds < 600 ? 74 : std::max(62.0f, 74 - (seconds - 600) * 0.006f);
    const float flue = seconds < 600 ? 220 : std::max(100.0f, 220 - (seconds - 600) * 0.05f);
    if (seconds % 20 == 0) c.update_water(water, now);
    if (seconds % 10 == 0) c.update_flue(flue, now);
    const auto d = c.evaluate(now, config);
    if (std::isfinite(d.floor) && d.floor < 85) assert(d.requested >= d.floor);
    assert(d.requested >= 65);
    if (d.requested == 65 && water < 63.5f) reached_65 = true;
  }
  assert(reached_65);
}

void check_sensor_fault_during_cooling() {
  const Parameters config{85,70,8,4,195,50000,120000};
  for (const bool water_fault : {false, true}) {
    for (const bool missing_sample : {false, true}) {
      Controller c;
      uint32_t fault_at = 0;
      bool reduced_after_recovery = false;
      for (uint32_t seconds = 0; seconds <= 3000; ++seconds) {
        const uint32_t now = seconds * 1000;
        const float water = seconds < 600 || seconds >= 1860 ? 74 : std::max(64.0f, 74 - (seconds - 600) * 0.004f);
        const float flue = seconds < 600 || seconds >= 1860 ? 220 : std::max(100.0f, 220 - (seconds - 600) * 0.06f);
        const bool fail = seconds >= 1800 && seconds < 1860;
        if (seconds % 20 == 0 && !(fail && water_fault && missing_sample))
          c.update_water(fail && water_fault ? NAN : water, now);
        if (seconds % 10 == 0 && !(fail && !water_fault && missing_sample))
          c.update_flue(fail && !water_fault ? NAN : flue, now);
        const auto d = c.evaluate(now, config);
        if (fail && d.reason == Reason::Sensor && fault_at == 0) {
          fault_at = seconds;
          const auto fault = missing_sample ? SampleHealth::Stale : SampleHealth::Invalid;
          assert(c.water_health(now) == (water_fault ? fault : SampleHealth::Ok));
          assert(c.flue_health(now) == (water_fault ? SampleHealth::Ok : fault));
          assert(d.requested == config.base);
          assert(c.burn_trend() == BurnTrend::Observing);
        }
        if (seconds >= 1860 && seconds < 1980) {
          assert(c.water_health(now) == SampleHealth::Ok);
          assert(c.flue_health(now) == SampleHealth::Ok);
          assert(d.requested == config.base);
          assert(d.reason == Reason::Phase || d.reason == Reason::Qualifying);
        }
        if (seconds >= 1980 && d.reason == Reason::Lower) reduced_after_recovery = true;
      }
      assert(fault_at >= 1800 && fault_at <= (missing_sample ? 1831 : 1800));
      assert(reduced_after_recovery);
    }
  }
}

void check_missing_first_samples() {
  const Parameters config{85,70,20,1.5f,195,40000,120000,65};
  Controller c;
  assert(c.evaluate(1000, config).reason == Reason::Waiting);
  assert(c.evaluate(21001, config).reason == Reason::Sensor);
  assert(c.flue_health(21001) == SampleHealth::Missing);
  assert(c.water_health(21001) == SampleHealth::Waiting);
  assert(c.evaluate(31001, config).reason == Reason::Sensor);
  assert(c.water_health(31001) == SampleHealth::Missing);
}

void check_reload_releases_fade_hold() {
  const Parameters config{85,70,20,1.5f,195,40000,120000,65};
  for (const float rise : {7.0f, 60.0f}) {
    Controller c;
    bool held = false, released = false;
    float trough = 1000;
    for (uint32_t s = 0; s <= 5000; ++s) {
      const auto now = s * 1000;
      float water, flue;
      if (s < 600) { water = 78; flue = 210; }
      else if (s < 3000) {
        water = std::max(70.0f, 78 - (s - 600) * 0.004f);
        flue = std::max(95.0f, 210 - (s - 600) * 0.06f);
      } else {
        water = 70;
        flue = std::min(95.0f + rise, 95.0f + (s - 3000) * 0.25f);
      }
      if (s % 10 == 0) c.update_flue(flue, now);
      if (s % 20 == 0) c.update_water(water, now);
      const auto d = c.evaluate(now, config);
      if (s == 2990) held = d.requested < 85;
      if (s >= 2400) trough = std::min(trough, c.flue());
      if (d.reason == Reason::ReloadRelease) {
        released = true;
        assert(d.requested == 85);
        assert(c.flue() >= trough + 10 && c.flue() < trough + 25);
      }
    }
    assert(held);
    assert(released == (rise > 20));
  }
}

void check_anticipates_rising_flue() {
  const Parameters config{85,70,20,1.5f,195,40000,120000,65};
  for (const float rate : {0.0f, 0.5f, 6.0f}) {
    Controller c;
    bool anticipated = false;
    for (uint32_t s = 0; s <= 900; ++s) {
      const auto now = s * 1000;
      const float flue = s < 300 ? 190 : std::min(240.0f, 190 + (s - 300) * rate / 60);
      if (s % 10 == 0) c.update_flue(rate == 0 ? 198 : flue, now);
      if (s % 20 == 0) c.update_water(73, now);
      const auto d = c.evaluate(now, config);
      if (d.reason == Reason::AnticipateLower) {
        // The first step comes before the hot band confirms a plain lower.
        if (!anticipated) assert(c.flue() < 205 && d.requested >= 83);
        anticipated = true;
      }
    }
    assert(anticipated == (rate > 1));
  }
}

void check_anticipates_cold_ignition() {
  const Parameters config{86,70,20,1.5f,195,30000,120000,65};
  for (const float water : {62.0f, 73.0f}) {
    Controller c;
    int entered = -1, anticipated = -1;
    bool released_on_plateau = false, released_after_fall = false;
    for (uint32_t s = 0; s <= 1500; ++s) {
      const auto now = s * 1000;
      const float flue = s < 900 ? std::min(240.0f, 150 + s * 24.0f / 60) : std::max(150.0f, 240 - (s - 900) * 0.5f);
      if (s % 10 == 0) c.update_flue(flue, now);
      if (s % 20 == 0) c.update_water(water, now);
      const auto d = c.evaluate(now, config);
      if (entered < 0 && d.reason != Reason::Phase && d.reason != Reason::Waiting) entered = s;
      if (anticipated < 0 && d.reason == Reason::AnticipateLower) anticipated = s;
      if (anticipated >= 0 && c.flue() >= 180 && d.reason == Reason::Phase) released_on_plateau = true;
      if (s > 1300 && d.reason == Reason::Phase && d.requested == 86) released_after_fall = true;
    }
    // A fast rise acts before the 120 s observation delay, even with cold water.
    assert(entered >= 0 && anticipated >= 0 && anticipated - entered < 120);
    assert(!released_on_plateau);
    assert(released_after_fall);
  }
}

void check_burnout_sustain_and_fast_reload() {
  const Parameters config{86,70,20,1.0f,195,30000,120000,65,8,25};
  Controller c;
  bool sustained = false, followed = false, released = false;
  float sustain_flue = NAN, release_trough = NAN;
  for (uint32_t s = 0; s <= 9000; ++s) {
    const auto now = s * 1000;
    float water, flue;
    if (s < 600) { water = 78; flue = 210; }
    else if (s < 6000) {
      water = std::max(68.0f, 78 - (s - 600) * 0.002f);
      flue = std::max(80.0f, 210 - (s - 600) * 0.05f);
    } else if (s < 8000) {
      water = 68;
      flue = 80;
    } else {
      water = 68;
      flue = std::min(200.0f, 80 + (s - 8000) * 0.5f);
    }
    if (s % 10 == 0) c.update_flue(flue, now);
    if (s % 20 == 0) c.update_water(water, now);
    const auto d = c.evaluate(now, config);
    if (d.reason == Reason::BurnoutSustain) {
      if (!sustained) sustain_flue = c.flue();
      sustained = true;
      assert(d.requested <= std::max(65.0f, std::floor(c.water()) - 3));
      if (s > 7000 && d.requested == 65) followed = true;
    }
    if (s == 7990) release_trough = c.flue();
    if (d.reason == Reason::ReloadRelease && !released) {
      released = true;
      assert(d.requested == 86);
      // The rise counts from the slow trough, so a short dip does not count.
      assert(c.flue() >= release_trough + 20 && c.flue() < release_trough + 30);
    }
  }
  assert(sustained && sustain_flue - 75 <= 25);
  assert(followed);
  assert(released);
}

void check_reload_enters_window_early() {
  const Parameters config{86,70,20,1.0f,195,30000,120000,65};
  // The first step needs a 3-minute prediction above target + 5 °C, so the
  // entry point depends on the rise rate: target - 40 °C only for a fast
  // reload, about target - 10 °C for a 6 °C/min rise.
  for (const float rate : {40.0f, 6.0f}) {
    Controller c;
    float first = NAN;
    uint32_t first_at = 0;
    for (uint32_t s = 0; s <= 2400; ++s) {
      const auto now = s * 1000;
      const float flue = s < 300 ? 100 : std::min(240.0f, 100 + (s - 300) * rate / 60);
      if (s % 10 == 0) c.update_flue(flue, now);
      if (s % 20 == 0) c.update_water(74, now);
      const auto d = c.evaluate(now, config);
      if (std::isnan(first) && d.reason == Reason::AnticipateLower) {
        first = c.flue();
        first_at = s;
      }
      // The early window holds the reduction instead of returning to 86.
      if (!std::isnan(first) && s < first_at + 300 && c.flue() < 235) assert(d.requested < 86);
    }
    if (rate > 20) assert(first >= 155 && first < 175);
    else assert(first > 180 && first < 196);
  }
}

void check_reload_false_alarms() {
  const Parameters config{86,70,20,1.0f,195,30000,120000,65};
  // 0: a short dip and recovery (stirring); 1: a brief fast rise that never
  // reaches the burn window; 2: a slow real reload at 6 °C/min.
  for (const int mode : {0, 1, 2}) {
    Controller c;
    int releases = 0;
    uint32_t released_at = 0;
    float saved = NAN, previous = NAN;
    for (uint32_t s = 0; s <= 4800; ++s) {
      const auto now = s * 1000;
      float water = 78, flue = 210;
      if (s >= 600) {
        water = std::max(72.0f, 78 - (s - 600) * 0.004f);
        flue = std::max(115.0f, 210 - (s - 600) * 0.06f);
      }
      if (s >= 3000) {
        const float t = static_cast<float>(s - 3000);
        if (mode == 0 && t < 200) flue = t < 20 ? 105 : std::min(127.0f, 105 + (t - 20) * 0.3f);
        if (mode == 1 && t < 200) flue = t < 60 ? 115 + t * 0.75f : std::max(115.0f, 160 - (t - 60) * 0.6f);
        if (mode == 2) flue = std::min(210.0f, 115 + t * 0.1f);
      }
      if (s % 10 == 0) c.update_flue(flue, now);
      if (s % 20 == 0) c.update_water(water, now);
      const auto d = c.evaluate(now, config);
      if (d.reason == Reason::ReloadRelease) {
        ++releases;
        released_at = s;
        saved = previous;
      }
      previous = d.requested;
      if (releases == 0 || s <= released_at) continue;
      if (mode == 1) {
        // Full setpoint until the deadline, then exactly the saved request.
        if (s < released_at + 300) assert(d.requested == 86);
        if (s == released_at + 300) assert(d.requested <= saved && d.requested < 86);
      }
      // The slow real reload keeps the full setpoint until the burn window.
      if (mode == 2 && c.flue() < 175) assert(d.requested == 86);
    }
    assert(releases == (mode == 0 ? 0 : 1));
  }
}

int main() {
  check_reload_false_alarms();
  check_burnout_sustain_and_fast_reload();
  check_reload_enters_window_early();
  check_anticipates_cold_ignition();
  check_anticipates_rising_flue();
  check_reload_releases_fade_hold();
  replay_december_4_5();
  check_near_setpoint_hysteresis();
  check_sigma_taper_cooling_is_not_fade_and_recovers();
  check_real_fade_at_full_sigma_demand();
  check_flue_target_change_restarts_dwell();
  check_trend_threshold_tracks_flue_target();
  check_selected_esp_defaults();
  check_max_setpoint_change_caps_live_request();
  check_fractional_water_allowance_change();
  check_one_degree_above_water();
  check_observed_voltage_points();
  check_observation_continues_after_water_floor_raise();
  check_cooling_continues_below_70();
  check_cooling_restarts_after_low_rebound();
  check_cooling_survives_small_temperature_gap();
  check_twenty_degree_reduction();
  check_sensor_fault_during_cooling();
  check_missing_first_samples();
  replay_two_observed_reloads();
  replay_november_30();
  replay_december_3();
  replay_chart();
  const Parameters config{85, 70, 8, 4, 195, 50000, 120000};
  Controller controller;
  uint32_t previous_step = 0;
  bool marked_before_reload = false;
  bool marked_final_cooling = false;
  bool cleared_after_reload = false;
  int steps = 0;
  // Synthetic two-burn replay. Cross the millis() rollover during the first burn.
  for (int sec = 0; sec <= 7200; ++sec) {
    const uint32_t now = 0xfffc0000u + uint32_t(sec) * 1000;
    float gas = 208;
    if (sec >= 600 && sec < 3300) gas = 208 - (sec - 600) * 0.045f;
    if (sec >= 3300 && sec < 3450) gas = 86.5f + (sec - 3300) * 0.8f;
    if (sec >= 3600) gas = 208 - (sec - 3600) * 0.035f;
    if (sec % 10 == 0) controller.update_flue(gas, now);
    if (sec % 20 == 0) controller.update_water(72, now);
    const auto d = controller.evaluate(now, config);
    if (sec < 600) assert(!controller.fading());
    assert(!controller.fading());
    if (d.reason == Reason::Lower || d.reason == Reason::Raise) {
      if (steps++) assert(now - previous_step >= config.dwell_ms);
      previous_step = now;
    }
    assert(d.requested >= 76);
    assert(!(controller.fading() && d.reason == Reason::Raise));
    if (sec == 3250) marked_before_reload = controller.burn_trend() == BurnTrend::FlueFalling;
    if (sec == 3440) cleared_after_reload = controller.burn_trend() == BurnTrend::Observing;
    if (sec == 7000) marked_final_cooling = controller.burn_trend() == BurnTrend::FlueFalling;
  }
  assert(steps >= 2 && marked_before_reload && cleared_after_reload && marked_final_cooling);
  const uint32_t stale = 0xfffc0000u + 7240000u;
  assert(controller.evaluate(stale, config).reason == Reason::Sensor);
  assert(!controller.fading());
  std::puts("Two burns, reload, stale samples, step spacing and clock rollover passed.");
}

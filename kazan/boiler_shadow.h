#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace boiler_shadow {

enum class Reason : uint8_t { Waiting, Qualifying, Sensor, Phase, WaterLimit, WaterFloorRaise, Hold, Lower, Raise, CoolingHold, CoolingLower, FadeHold, ReloadRelease, AnticipateLower, BurnoutSustain, FadeLower };
enum class BurnTrend : uint8_t { Observing, NearSetpoint, FlueFalling, Suspected, Cooling };
enum class SampleHealth : uint8_t { Ok, Waiting, Missing, Invalid, Stale };

inline bool sample_problem(SampleHealth health) {
  return health != SampleHealth::Ok && health != SampleHealth::Waiting;
}

inline const char *sample_health_name(SampleHealth health) {
  switch (health) {
    case SampleHealth::Ok: return "Rendben";
    case SampleHealth::Waiting: return "Első mintára vár";
    case SampleHealth::Missing: return "Nem érkezett első minta";
    case SampleHealth::Invalid: return "Érvénytelen vagy tartományon kívüli minta";
    case SampleHealth::Stale: return "Elavult minta";
  }
  return "Ismeretlen";
}

struct Parameters {
  float base;
  float minimum;
  float max_reduction;
  float water_allowance;
  float flue_target;
  uint32_t dwell_ms;
  uint32_t qualify_ms;
  float minimum_setpoint{70};
  float sigma_full_fan_delta{8};
  float burnout_flue_gap{25};
};

struct Decision {
  float requested;
  float floor;
  Reason reason;
};

// Single observed voltage points only, for the log. They do not prove a stable
// voltage range or provide a mapping for unobserved setpoints.
inline float observed_voltage(float requested) {
  if (requested == 68.0f) return 1.31f;
  if (requested == 72.0f) return 3.23f;
  if (requested == 75.0f) return 4.55f;
  return NAN;
}

inline const char *reason_name(Reason reason) {
  switch (reason) {
    case Reason::Waiting: return "waiting-for-samples";
    case Reason::Qualifying: return "observing-phase";
    case Reason::Sensor: return "invalid-or-stale-sample";
    case Reason::Phase: return "outside-observation-window";
    case Reason::WaterLimit: return "water-limit";
    case Reason::WaterFloorRaise: return "water-floor-raise";
    case Reason::Hold: return "hold";
    case Reason::Lower: return "lower";
    case Reason::Raise: return "raise";
    case Reason::CoolingHold: return "cooling-hold";
    case Reason::CoolingLower: return "cooling-lower";
    case Reason::FadeHold: return "fade-end-hold";
    case Reason::ReloadRelease: return "reload-release";
    case Reason::AnticipateLower: return "anticipate-lower";
    case Reason::BurnoutSustain: return "burnout-sustain";
    case Reason::FadeLower: return "fade-end-lower";
  }
  return "unknown";
}

inline const char *burn_trend_name(BurnTrend trend) {
  switch (trend) {
    case BurnTrend::Observing: return "observing";
    case BurnTrend::NearSetpoint: return "near-setpoint";
    case BurnTrend::FlueFalling: return "flue-falling";
    case BurnTrend::Suspected: return "suspected-fade";
    case BurnTrend::Cooling: return "both-cooling";
  }
  return "unknown";
}

class Controller {
 public:
  void update_water(float value, uint32_t now) { water_.update(value, now, 1, 120); }

  void update_flue(float value, uint32_t now) {
    const uint32_t elapsed = now - flue_.timestamp;
    const bool continuous = flue_.fresh(now, FLUE_AGE_MS);
    flue_.update(value, now, 10, 300);
    if (!flue_.valid) return;
    const float weight = 1.0f - std::exp(-static_cast<float>(elapsed) / 20000.0f);
    filtered_flue_ = continuous ? filtered_flue_ + weight * (value - filtered_flue_) : value;
  }

  float water() const { return water_.valid ? water_.value : NAN; }
  float flue() const { return flue_.valid ? filtered_flue_ : NAN; }

  SampleHealth water_health(uint32_t now) const { return water_.health(now, started_at_, WATER_AGE_MS); }
  SampleHealth flue_health(uint32_t now) const { return flue_.health(now, started_at_, FLUE_AGE_MS); }

  Decision evaluate(uint32_t now, const Parameters &config) {
    if (!started_) {
      started_ = true;
      started_at_ = now;
      requested_ = config.base;
      previous_base_ = config.base;
    } else if (previous_base_ != config.base) {
      previous_base_ = config.base;
      hot_timer_.running = false;
      cold_timer_.running = false;
      // A new maximum is an explicit user decision: drop a pending rollback.
      reload_pending_ = false;
      if (requested_ > config.base) {
        requested_ = config.base;
        last_change_ = now;
        stepped_ = true;
      }
    }

    if (previous_flue_target_ != config.flue_target) {
      hot_timer_.running = false;
      cold_timer_.running = false;
      previous_flue_target_ = config.flue_target;
    }

    const auto water_status = water_health(now);
    const auto flue_status = flue_health(now);
    if (water_status != SampleHealth::Ok || flue_status != SampleHealth::Ok) {
      cooling_eligible_ = false;
      stepped_ = false;
      fade_hold_ = false;
      burnout_ = false;
      reload_pending_ = false;
      slope_started_ = false;
      slow_started_ = false;
      flue_slope_ = 0;
      qualify_after_fault_ = qualify_after_fault_ || sample_problem(water_status) || sample_problem(flue_status);
      reset_trend();
      return release(config, sample_problem(water_status) || sample_problem(flue_status)
                                 ? Reason::Sensor : Reason::Waiting, NAN);
    }
    update_slope(now);
    slow_flue_ = slow_started_ ? slow_flue_ + (1.0f - std::exp(-static_cast<float>(now - slow_at_) / 60000.0f)) *
        (filtered_flue_ - slow_flue_) : filtered_flue_;
    slow_started_ = true;
    slow_at_ = now;
    const bool full_fan_demand = requested_ - water_.value >= config.sigma_full_fan_delta;
    const float near_limit = config.base - config.water_allowance;
    const bool still_near = burn_trend_ == BurnTrend::NearSetpoint && water_.value > near_limit - 1;
    if (water_.value >= near_limit || still_near) {
      reset_trend();
      burn_trend_ = BurnTrend::NearSetpoint;
    } else {
      if (burn_trend_ == BurnTrend::NearSetpoint) burn_trend_ = BurnTrend::Observing;
      observe_trend(now, config.flue_target, full_fan_demand);
    }
    if (burn_trend_ == BurnTrend::Observing || burn_trend_ == BurnTrend::NearSetpoint)
      cooling_eligible_ = false;

    if (fade_hold_) {
      // The slow flue ignores short dips (door opening, stirring the embers),
      // so a dip and its recovery do not look like a rise above the trough.
      fade_trough_ = std::min(fade_trough_, slow_flue_);
      const float rise = filtered_flue_ - fade_trough_;
      if (rise >= RELOAD_RISE_C) {
        // A sustained rise above the burn-out trough means a new load:
        // return the full setpoint so Sigma can give ignition draft.
        reload_pending_ = true;
        reload_at_ = now;
        reload_request_ = requested_;
        fade_hold_ = false;
        burnout_ = false;
        cooling_eligible_ = false;
        reset_trend();
        return release(config, Reason::ReloadRelease, NAN);
      }
    }
    if (reload_pending_) {
      if (filtered_flue_ >= config.flue_target - 20) {
        reload_pending_ = false;
      } else if (now - reload_at_ >= RELOAD_MAX_MS ||
                 (now - reload_at_ >= RELOAD_CONFIRM_MS && flue_slope_ < MIN_RISE_PER_MIN)) {
        // No real burn followed the release; a slow but steady rise gets
        // more time, up to a bounded limit.
        // No real burn followed the release: return to the reduced request.
        reload_pending_ = false;
        fade_hold_ = true;
        fade_trough_ = slow_flue_;
        requested_ = std::min(reload_request_, config.base);
        last_change_ = now;
        stepped_ = true;
      }
    }

    const float floor = std::ceil(std::max({config.minimum_setpoint, water_.value + config.water_allowance,
                                          config.base - config.max_reduction}));
    // Final burn-out: the flue barely exceeds the water, so nothing burns.
    // Request just below the current water so TECH enters its ember-keeping
    // mode with the fan stopped, and follow the cooling water down so TECH
    // never drops 5 °C below the request and restarts the fan.
    if (!burnout_ && (burn_trend_ == BurnTrend::Cooling || fade_hold_) && flue_slope_ <= 0.5f &&
        std::max(filtered_flue_, slow_flue_) - water_.value <= config.burnout_flue_gap) {
      burnout_ = true;
      if (!fade_hold_) fade_trough_ = slow_flue_;
      fade_hold_ = true;
    }
    if (burnout_) {
      hot_timer_.running = false;
      cold_timer_.running = false;
      const float sustain = std::max(config.minimum_setpoint, std::floor(water_.value) - BURNOUT_MARGIN_C);
      if (requested_ > sustain) return change(sustain - requested_, now, floor, Reason::BurnoutSustain);
      return {requested_, floor, Reason::BurnoutSustain};
    }

    // When our own reduction has put Sigma into its taper band, falling flue
    // may be self-inflicted. Keep observing the trend, but raise the setpoint
    // to restore full fan demand instead of holding or lowering it. Only
    // confirmed cooling (which requires full demand) follows the fade down.
    const bool own_throttle = !full_fan_demand && requested_ < config.base &&
        burn_trend_ != BurnTrend::Cooling;
    // Suspicion holds the current TECH request even below the observation
    // band. Only confirmed cooling permits a further reduction.
    const bool fade_protection = fading() && !own_throttle;
    const bool cooling_trial = !own_throttle && (fade_protection || (stepped_ && requested_ < config.base &&
        (burn_trend_ == BurnTrend::FlueFalling || fading())) ||
        (cooling_eligible_ && (water_.value >= config.minimum || requested_ < config.base)));
    const float minimum_request = std::min(floor, config.base);
    if (requested_ >= config.base) fade_hold_ = false;
    // Anticipate overshoot: above the flue target and still rising fast
    // enough to pass the hot band within the lookahead. A fast rise (reload)
    // already counts from well below the target.
    const float predicted = filtered_flue_ + std::max(0.0f, flue_slope_) * LOOKAHEAD_MIN;
    const bool fast_rise = flue_slope_ >= FAST_RISE_PER_MIN &&
        filtered_flue_ >= config.flue_target - EARLY_ENTRY_C;
    const bool rising_hot = !cooling_trial && flue_slope_ >= MIN_RISE_PER_MIN &&
        predicted > config.flue_target + 5 && (filtered_flue_ > config.flue_target || fast_rise);
    // Open the window early for a rising hot flue (cold water or a reload
    // below the normal band) and keep it while our reduction is active, so
    // the request does not jump back to the full setpoint.
    const bool early_window = !fade_hold_ && (rising_hot || (requested_ < config.base &&
        (fast_rise || (water_.value < config.minimum && filtered_flue_ >= config.flue_target - 20))));
    if (!cooling_trial && !early_window &&
        (water_.value < config.minimum || filtered_flue_ < config.flue_target - 20)) {
      // After a confirmed burn-out, keep the reduced request instead of
      // returning to the factory setpoint. The water margin still applies.
      if (!fade_hold_) return release(config, Reason::Phase, NAN);
      hot_timer_.running = false;
      cold_timer_.running = false;
      if (requested_ < minimum_request)
        return change(minimum_request - requested_, now, floor, Reason::WaterFloorRaise);
      // Follow the cooling water down so Sigma stays in its taper band and
      // the fan does not speed up while the embers die. Not while the flue
      // is recovering.
      if ((!stepped_ || now - last_change_ >= config.dwell_ms) && requested_ - 1 >= floor &&
          flue_slope_ <= 0.5f && filtered_flue_ < config.flue_target - 20)
        return change(-1, now, floor, Reason::FadeLower);
      return {requested_, floor, Reason::FadeHold};
    }
    // A fast rise skips the observation delay, except after a sample fault,
    // which always needs the full delay first.
    bool qualified = fade_protection;
    if (!qualified) {
      const bool observed = phase_timer_.held(true, now, config.qualify_ms);
      if (observed) qualify_after_fault_ = false;
      qualified = observed || (rising_hot && !qualify_after_fault_);
    }
    if (requested_ < minimum_request) {
      // Protect the water margin immediately and keep the observation window.
      return change(minimum_request - requested_, now, floor, Reason::WaterFloorRaise);
    }
    if (floor >= config.base) return {requested_, floor, Reason::WaterLimit};
    if (!qualified) return {requested_, floor, Reason::Qualifying};
    if (burn_trend_ == BurnTrend::FlueFalling) cooling_eligible_ = true;

    const bool can_step = !stepped_ || now - last_change_ >= config.dwell_ms;
    if (cooling_trial) {
      hot_timer_.running = false;
      cold_timer_.running = false;
      if (burn_trend_ == BurnTrend::Cooling && can_step && requested_ - 1 >= floor) {
        if (!fade_hold_) fade_trough_ = slow_flue_;
        fade_hold_ = true;
        return change(-1, now, floor, Reason::CoolingLower);
      }
      return {requested_, floor, Reason::CoolingHold};
    }

    const bool hot = hot_timer_.held(filtered_flue_ > config.flue_target + 5, now, config.dwell_ms);
    const bool cold = cold_timer_.held((own_throttle || !fading()) && filtered_flue_ < config.flue_target - 5,
                                       now, config.dwell_ms);
    if (!can_step) return {requested_, floor, Reason::Hold};
    if (rising_hot && requested_ - 1 >= floor) {
      const float step = std::min(predicted > config.flue_target + 15 ? 2.0f : 1.0f,
                                  std::floor(requested_ - floor));
      return change(-step, now, floor, Reason::AnticipateLower);
    }
    if (hot && requested_ - 1 >= floor) return change(-1, now, floor, Reason::Lower);
    if (cold && requested_ < config.base) return change(1, now, floor, Reason::Raise);
    return {requested_, floor, hot ? Reason::WaterLimit : Reason::Hold};
  }

  BurnTrend burn_trend() const { return burn_trend_; }
  bool fading() const { return burn_trend_ == BurnTrend::Suspected || burn_trend_ == BurnTrend::Cooling; }
  bool full_fan_demand(uint32_t now, float sigma_delta) const {
    return started_ && water_.fresh(now, WATER_AGE_MS) && requested_ - water_.value >= sigma_delta;
  }
  float flue_slope() const { return flue_slope_; }

 private:
  void update_slope(uint32_t now) {
    if (!slope_started_) {
      slope_started_ = true;
      slope_ref_ = filtered_flue_;
      slope_at_ = now;
      flue_slope_ = 0;
      return;
    }
    const uint32_t elapsed = now - slope_at_;
    if (elapsed < SLOPE_WINDOW_MS) return;
    flue_slope_ = (filtered_flue_ - slope_ref_) * 60000.0f / static_cast<float>(elapsed);
    slope_ref_ = filtered_flue_;
    slope_at_ = now;
  }

  void reset_trend() {
    trend_started_ = armed_ = false;
    burn_trend_ = BurnTrend::Observing;
    falling_minutes_ = 0;
    active_timer_.running = false;
  }

  void observe_trend(uint32_t now, float flue_target, bool full_fan_demand) {
    const float gap = filtered_flue_ - water_.value;
    if (gap < 8 && burn_trend_ == BurnTrend::Observing) { reset_trend(); return; }
    if (active_timer_.held(gap >= 70 && filtered_flue_ >= 150, now, 120000)) armed_ = true;
    if (!trend_started_) {
      trend_started_ = true;
      trend_at_ = now;
      previous_gas_ = filtered_flue_;
      previous_gap_ = gap;
      trough_ = filtered_flue_;
    }
    if (burn_trend_ != BurnTrend::Observing) {
      trough_ = std::min(trough_, filtered_flue_);
      if (filtered_flue_ >= trough_ + 4) {
        // Only confirmed cooling can re-arm without a fresh hot burn.
        const bool was_cooling = burn_trend_ == BurnTrend::Cooling;
        reset_trend();
        armed_ = was_cooling;
        return;
      }
      const float water_drop = cooling_start_water_ - water_.value;
      if (water_drop <= 0.5f) {
        burn_trend_ = BurnTrend::FlueFalling;
      } else if (full_fan_demand && now - cooling_started_at_ >= 300000 && water_drop >= 2 &&
                 cooling_start_flue_ - filtered_flue_ >= 8) {
        burn_trend_ = BurnTrend::Cooling;
      } else if (full_fan_demand && burn_trend_ == BurnTrend::FlueFalling && water_drop >= 1) {
        burn_trend_ = BurnTrend::Suspected;
      }
    }
    if (now - trend_at_ < 60000) return;
    if (armed_ && previous_gas_ - filtered_flue_ >= 0.4f && previous_gap_ - gap >= 0.3f) {
      if (falling_minutes_ < 3) ++falling_minutes_;
      if (falling_minutes_ == 3 && burn_trend_ == BurnTrend::Observing && gap <= 120 &&
          filtered_flue_ <= std::min(190.0f, flue_target - 5)) {
        burn_trend_ = BurnTrend::FlueFalling;
        cooling_started_at_ = now;
        cooling_start_water_ = water_.value;
        cooling_start_flue_ = filtered_flue_;
        trough_ = filtered_flue_;
      }
    } else {
      falling_minutes_ = 0;
    }
    previous_gas_ = filtered_flue_;
    previous_gap_ = gap;
    trend_at_ = now;
  }
  static constexpr uint32_t WATER_AGE_MS = 30000;
  static constexpr uint32_t FLUE_AGE_MS = 20000;
  // Trial value: the Dec 24 afternoon rebound after burn-out was about 7 °C.
  static constexpr float RELOAD_RISE_C = 20;
  // Trial values: logged overshoots rose 4-16 °C/min and peaked 2-9 min
  // after crossing the flue target.
  static constexpr uint32_t SLOPE_WINDOW_MS = 30000;
  static constexpr float LOOKAHEAD_MIN = 3;
  static constexpr float MIN_RISE_PER_MIN = 1;
  // Trial values: a reload rose 40 °C/min; the window opens 40 °C below the
  // flue target for such a rise.
  static constexpr float FAST_RISE_PER_MIN = 5;
  static constexpr float EARLY_ENTRY_C = 40;
  // A fast rise this far above the burn-out trough is a reload.
  // A reload that does not reach the burn window within this time was a
  // false alarm: return to the reduced request.
  static constexpr uint32_t RELOAD_CONFIRM_MS = 300000;
  static constexpr uint32_t RELOAD_MAX_MS = 900000;
  // The local water reads about 1.5-2 °C above TECH's; stay below TECH's
  // water but well inside its 5 °C restart band.
  static constexpr float BURNOUT_MARGIN_C = 3;

  struct Sample {
    float value{0};
    uint32_t timestamp{0};
    bool seen{false};
    bool valid{false};

    void update(float next, uint32_t now, float minimum, float maximum) {
      seen = true;
      valid = std::isfinite(next) && next >= minimum && next <= maximum;
      timestamp = now;
      if (valid) value = next;
    }

    bool fresh(uint32_t now, uint32_t max_age) const {
      return valid && now - timestamp <= max_age;
    }

    SampleHealth health(uint32_t now, uint32_t started_at, uint32_t max_age) const {
      if (!seen) return now - started_at > max_age ? SampleHealth::Missing : SampleHealth::Waiting;
      if (!valid) return SampleHealth::Invalid;
      return fresh(now, max_age) ? SampleHealth::Ok : SampleHealth::Stale;
    }
  };

  struct Timer {
    uint32_t start{0};
    bool running{false};

    bool held(bool condition, uint32_t now, uint32_t duration) {
      if (!condition) {
        running = false;
        return false;
      }
      if (!running) {
        running = true;
        start = now;
      }
      return now - start >= duration;
    }
  };

  Decision release(const Parameters &config, Reason reason, float floor) {
    requested_ = config.base;
    phase_timer_.running = false;
    hot_timer_.running = false;
    cold_timer_.running = false;
    return {requested_, floor, reason};
  }

  Decision change(float step, uint32_t now, float floor, Reason reason) {
    requested_ += step;
    last_change_ = now;
    stepped_ = true;
    return {requested_, floor, reason};
  }

  Sample water_;
  Sample flue_;
  Timer phase_timer_;
  Timer hot_timer_;
  Timer cold_timer_;
  Timer active_timer_;
  uint32_t trend_at_{0};
  uint32_t cooling_started_at_{0};
  float cooling_start_water_{0}, cooling_start_flue_{0};
  float previous_gas_{0}, previous_gap_{0}, trough_{0};
  uint8_t falling_minutes_{0};
  bool trend_started_{false}, armed_{false};
  BurnTrend burn_trend_{BurnTrend::Observing};
  float filtered_flue_{0};
  float requested_{0};
  float previous_flue_target_{NAN};
  float previous_base_{NAN};
  uint32_t last_change_{0};
  bool started_{false};
  uint32_t started_at_{0};
  bool stepped_{false};
  bool cooling_eligible_{false};
  bool fade_hold_{false};
  float fade_trough_{0};
  bool slope_started_{false};
  float slope_ref_{0};
  uint32_t slope_at_{0};
  float flue_slope_{0};
  bool qualify_after_fault_{false};
  bool burnout_{false};
  bool reload_pending_{false};
  uint32_t reload_at_{0};
  float reload_request_{0};
  bool slow_started_{false};
  uint32_t slow_at_{0};
  float slow_flue_{0};
};

// Keep the controller out of the ESPHome-generated component declarations.
inline Controller &device_controller() {
  static Controller controller;
  return controller;
}

}  // namespace boiler_shadow

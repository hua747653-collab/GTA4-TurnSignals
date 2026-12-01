#pragma once

class LampSink
{
public:
    virtual ~LampSink() = default;
    virtual void SetIndicator(bool on) = 0;
    virtual void SetHazard(bool on) = 0;
};

// Manual turn signal state machine ported from FusionFix's turnindicators
// module (manual mode only): left tap, right tap, both taps toggle hazard.
class TurnSignalController
{
public:
    explicit TurnSignalController(int blink_interval_ms = 400, int hazard_window_ms = 300);

    // player_driving=false turns the lamps off once and resets the state.
    void Update(bool player_driving, float dt_ms, bool left_tap, bool right_tap, LampSink& sink);

    int CurrentBlinker() const;
    bool HazardOn() const;
    void TurnOff(LampSink& sink);

private:
    bool IsIdle() const;
    void ToggleHazard(LampSink& sink);

    int blink_interval_ms_;
    int hazard_window_ms_;
    int last_side_tap_ = 0;
    float side_tap_age_ms_ = 1000000.0f;
    int current_blinker_ = 0;
    bool blinkers_active_ = false;
    bool blink_state_ = false;
    float blink_timer_ = 0.0f;
    bool should_stop_blinking_ = false;
    float final_blink_timer_ = 0.0f;
    int pending_blinker_ = 0;
    bool manual_hazard_ = false;
};

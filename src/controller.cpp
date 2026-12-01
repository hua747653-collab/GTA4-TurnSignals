#include "controller.h"

namespace
{
    void ClearBlinker(int& current_blinker, bool& blinkers_active, bool& blink_state,
                      float& blink_timer, bool& should_stop_blinking, float& final_blink_timer,
                      int& pending_blinker)
    {
        current_blinker = 0;
        blinkers_active = false;
        blink_state = false;
        blink_timer = 0.0f;
        should_stop_blinking = false;
        final_blink_timer = 0.0f;
        pending_blinker = 0;
    }
}

TurnSignalController::TurnSignalController(int blink_interval_ms, int hazard_window_ms)
    : blink_interval_ms_(blink_interval_ms), hazard_window_ms_(hazard_window_ms)
{
}

void TurnSignalController::ToggleHazard(LampSink& sink)
{
    manual_hazard_ = !manual_hazard_;
    sink.SetHazard(manual_hazard_);
    if (manual_hazard_)
    {
        sink.SetIndicator(false);
        ClearBlinker(current_blinker_, blinkers_active_, blink_state_, blink_timer_,
                     should_stop_blinking_, final_blink_timer_, pending_blinker_);
    }
}

void TurnSignalController::Update(bool player_driving, float dt_ms, bool left_tap, bool right_tap,
                                  LampSink& sink)
{
    if (!player_driving)
    {
        if (!IsIdle())
            TurnOff(sink);
        return;
    }

    side_tap_age_ms_ += dt_ms;
    if (side_tap_age_ms_ > 1000000.0f)
        side_tap_age_ms_ = 1000000.0f;

    if (left_tap && right_tap)
    {
        ToggleHazard(sink);
        last_side_tap_ = 0;
        side_tap_age_ms_ = 1000000.0f;
    }
    else if (left_tap || right_tap)
    {
        const int side = left_tap ? 1 : 2;
        const bool hazard_combo = last_side_tap_ != 0 && last_side_tap_ != side &&
                                  side_tap_age_ms_ <= static_cast<float>(hazard_window_ms_);

        if (hazard_combo)
        {
            ToggleHazard(sink);
            last_side_tap_ = 0;
            side_tap_age_ms_ = 1000000.0f;
        }
        else
        {
            if (manual_hazard_)
            {
                manual_hazard_ = false;
                sink.SetHazard(false);
            }

            if (current_blinker_ == side && blinkers_active_)
            {
                sink.SetIndicator(false);
                ClearBlinker(current_blinker_, blinkers_active_, blink_state_, blink_timer_,
                             should_stop_blinking_, final_blink_timer_, pending_blinker_);
            }
            else if (current_blinker_ != 0 && blinkers_active_)
            {
                // Switching sides: finish the current on/off cycle first.
                should_stop_blinking_ = true;
                final_blink_timer_ = 0.0f;
                pending_blinker_ = side;
            }
            else
            {
                current_blinker_ = side;
                blinkers_active_ = true;
                blink_timer_ = 0.0f;
                blink_state_ = true;
                sink.SetIndicator(true);
                pending_blinker_ = 0;
            }

            last_side_tap_ = side;
            side_tap_age_ms_ = 0.0f;
        }
    }

    if (blinkers_active_ && !should_stop_blinking_)
    {
        blink_timer_ += dt_ms;
        if (blink_timer_ >= static_cast<float>(blink_interval_ms_))
        {
            blink_state_ = !blink_state_;
            blink_timer_ = 0.0f;
            sink.SetIndicator(blink_state_);
        }
    }
    else if (should_stop_blinking_ && blinkers_active_)
    {
        final_blink_timer_ += dt_ms;
        blink_timer_ += dt_ms;

        if (blink_timer_ >= static_cast<float>(blink_interval_ms_))
        {
            if (blink_state_)
            {
                sink.SetIndicator(false);
                blink_state_ = false;
                blink_timer_ = 0.0f;
            }
            else
            {
                blinkers_active_ = false;
                current_blinker_ = 0;
                should_stop_blinking_ = false;
                blink_state_ = false;
                blink_timer_ = 0.0f;
            }
        }

        if (final_blink_timer_ >= static_cast<float>(blink_interval_ms_ * 2))
        {
            sink.SetIndicator(false);
            blinkers_active_ = false;
            current_blinker_ = 0;
            should_stop_blinking_ = false;
            blink_state_ = false;
            blink_timer_ = 0.0f;
        }
    }

    if (!blinkers_active_ && pending_blinker_ != 0)
    {
        current_blinker_ = pending_blinker_;
        blinkers_active_ = true;
        blink_timer_ = 0.0f;
        blink_state_ = true;
        sink.SetIndicator(true);
        pending_blinker_ = 0;
        should_stop_blinking_ = false;
        final_blink_timer_ = 0.0f;
    }
}

int TurnSignalController::CurrentBlinker() const
{
    return current_blinker_;
}

bool TurnSignalController::HazardOn() const
{
    return manual_hazard_;
}

void TurnSignalController::TurnOff(LampSink& sink)
{
    sink.SetIndicator(false);
    sink.SetHazard(false);
    ClearBlinker(current_blinker_, blinkers_active_, blink_state_, blink_timer_,
                 should_stop_blinking_, final_blink_timer_, pending_blinker_);
    manual_hazard_ = false;
    last_side_tap_ = 0;
    side_tap_age_ms_ = 1000000.0f;
}

bool TurnSignalController::IsIdle() const
{
    return current_blinker_ == 0 && !blinkers_active_ && pending_blinker_ == 0 &&
           !manual_hazard_ && !should_stop_blinking_ && !blink_state_;
}

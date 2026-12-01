#pragma once

#include "settings.h"

struct InputFrame
{
    bool left_down = false;
    bool right_down = false;
};

// Keyboard keys from settings plus (optionally) gamepad LB/RB on pad 0.
InputFrame PollInput(const Settings& settings);

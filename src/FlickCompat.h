#pragma once
#if __has_include("SKSE/InputMap.h")
#include "SKSE/InputMap.h"
#else
// SKSE key numbering, used by FLICK header constants only.
namespace SKSE::InputMap {
    enum { kMacro_MouseButtonOffset = 256, kMacro_GamepadOffset = 266,
        kGamepadButtonOffset_DPAD_UP = 266, kGamepadButtonOffset_DPAD_DOWN,
        kGamepadButtonOffset_DPAD_LEFT, kGamepadButtonOffset_DPAD_RIGHT,
        kGamepadButtonOffset_START, kGamepadButtonOffset_BACK,
        kGamepadButtonOffset_LEFT_THUMB, kGamepadButtonOffset_RIGHT_THUMB,
        kGamepadButtonOffset_LEFT_SHOULDER, kGamepadButtonOffset_RIGHT_SHOULDER,
        kGamepadButtonOffset_A, kGamepadButtonOffset_B, kGamepadButtonOffset_X,
        kGamepadButtonOffset_Y, kGamepadButtonOffset_LT, kGamepadButtonOffset_RT };
}
#endif

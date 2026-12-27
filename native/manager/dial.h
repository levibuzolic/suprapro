#pragma once
#include "nbt/controller/input.hpp"

namespace suprapro {
// Manager sends no turn for the first absolute position of a new feed.
// A horizontal nudge also supplies a position and has an explicit direction.
inline int dialSteps(const nbt::controller::Event &event) {
    if(event.rotation) return event.rotation;
    if(event.pressed&(NBT_CONTROLLER_PUSH|NBT_CONTROLLER_BACK)) return 0;
    const uint32_t horizontal=event.pressed&(NBT_CONTROLLER_TILT_LEFT|NBT_CONTROLLER_TILT_RIGHT);
    return horizontal==NBT_CONTROLLER_TILT_RIGHT?1:horizontal==NBT_CONTROLLER_TILT_LEFT?-1:0;
}
}

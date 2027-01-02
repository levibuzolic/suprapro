#pragma once
#include "nbt/controller/input.hpp"

namespace suprapro {
// Back is handled by the caller. A turn wins over a simultaneous press.
// Check held keys as well as edges: adding Up while holding Right is still
// diagonal. Require neutral between gestures, including a change of tilt.
template<class Screen>
inline void liveControllerInput(Screen &screen,const nbt_controller_wire_state &state,
                                const nbt::controller::Event &event) {
    if(!state.connected) return;
    if(event.rotation) { screen.turn(event.rotation); return; }
    if(event.released || state.keys!=event.pressed) return;
    switch(event.pressed) {
    case NBT_CONTROLLER_PUSH: screen.press(); break;
    case NBT_CONTROLLER_TILT_UP: screen.layout(-1); break;
    case NBT_CONTROLLER_TILT_DOWN: screen.layout(1); break;
    }
}
}

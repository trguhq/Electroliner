// What stands beside a switch: the stand, the throw or the machine that moves its points (src/switch_stand.cpp; docs/DATA.md,
// "What stands at a switch"). Which form stands at which switch, where and on which side is the world's to say
// (src/world.cpp, switch_find); this draws it.
#pragma once
#include "gfx.h"

enum {
    SWS_NONE = 0,
    SWS_HIGH,       // a hand-thrown switch in a running track: a high stand, its red vane and its lamp above a car's floor
    SWS_LOW,        // a hand-thrown switch beside a running track, in the wired yard at Harrison Street, or on the 'L': a low stand with its target and lamp
    SWS_THROW,      // a yard switch: a ground throw, no target and no lamp
    SWS_MACHINE,    // worked from a tower by power: the machine beside the points
    SWS_CRANK,      // worked from a tower by hand: the crank on the head block and the pipe that comes to it
};
struct SwitchStand {
    V3 o;           // on the middle line of the track the switch lies in, at the top of the rails, where the head block is
    V3 t, out;      // level unit ways: along that track, the way the other track leaves; toward the side the stand is on
    double reach;   // from that middle line out to the stand
    int form;       // SWS_*
    bool indicator; // a hand-thrown switch in a main track where the block signals of 1938 are: the push-button indicator on its post and the circuit controller
    double pipe;    // SWS_CRANK: the pipe leaves this way along t (+1 or -1), toward its tower
};
void switch_stand(MeshBuilder& mb, const SwitchStand& s);

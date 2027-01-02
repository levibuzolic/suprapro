#pragma once
#include "nbt/controller/input.hpp"
#include <errno.h>
#include <sys/socket.h>

namespace suprapro {
// Suppress input until the old focus owner's backlog is gone. Re-arm only
// from a new neutral state. Bound work per frame even for a busy descriptor.
inline bool drainingController(int fd,nbt::controller::Input &knob,unsigned budget=64) {
    uint8_t packet[NBT_CONTROLLER_WIRE_SIZE+1];
    unsigned i=0;
    for(;i<budget && fd>=0;++i) {
        ssize_t n=recv(fd,packet,sizeof packet,MSG_DONTWAIT);
        if(n>=0 || errno==EINTR) continue;
        break;
    }
    if(fd>=0 && i==budget) return true;
    knob.reset();
    return false;
}
}

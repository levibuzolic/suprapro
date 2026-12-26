#pragma once
#include "canvas.h"
#include <cassert>
#include <cstdio>

namespace suprapro {
// Only the host gallery tools create launcher artwork.
inline void writeBadge(uint32_t *pixels,bool live) {
    // Small dial for Manager's launcher, using the dashboard primitives.
    Canvas icon(pixels);
    icon.box(0,0,256,256,surface);
    icon.arc(128,133,97,135,405,18,track,Round);
    icon.arc(128,133,97,135,313,18,live?blue:red,Round);
    for(int i=0;i<10;i++) icon.tick(128,133,135+30*i,69,79,5,muted);
    icon.line(128,133,177,81,10,ink,true);
    icon.box(113,118,30,30,ink,15);
    icon.text(live?"LIVE":"SP",128,202,30,ink,Centre);
    FILE *badge=fopen(live?"live-badge.bgra":"badge.bgra","wb");
    assert(badge);
    for(int y=0;y<256;y++) assert(fwrite(pixels+y*Width,4,256,badge)==256);
    assert(!fclose(badge));
}
}

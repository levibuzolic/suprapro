#include "drive.h"
#include <cassert>

using namespace suprapro;

int main() {
    Drive drive;
    snapshot s={};
    Trail trail;
    static uint32_t pixels[Width*Height];
    Canvas out(pixels);
    drawDrive(out,drive,0,Settings());
    drawDirection(out,drive);
    assert(!out.missingGlyph && !drive.combined.valid && !drive.engine[BOOST].valid);
    s.time=1000;
    put(&s,BOOST,-7);
    put(&s,OIL,-15);
    drive.observe(s,trail);
    assert(drive.engine[BOOST].value==-7 && drive.engine[OIL].value==-15);
    assert(!drive.lateral.valid && !drive.seconds(500));

    s.time=1100;
    put(&s,BOOST,15);
    put(&s,RPM,6120);
    put(&s,OIL,95);
    put(&s,COOLANT,101);
    put(&s,INTAKE,44);
    put(&s,TRANS,88);
    trail.observe(1040,true,.3,-.4);
    trail.observe(1090,true,-.24,.07);
    drive.observe(s,trail);
    assert(drive.left.value==.3 && drive.right.value==.24 && drive.lateral.value==.3);
    assert(drive.braking.value==.4 && drive.accel.value==.07);
    assert(std::abs(drive.combined.value-.5)<1e-9);
    assert(std::abs(drive.reach[gm::sector(.3,-.4)]-.5)<1e-9);
    assert(std::abs(drive.reach[gm::sector(-.24,.07)]-.25)<1e-9);

    out.box(0,0,Width,Height,0);
    drawEnvelope(out,drive,1);
    assert(pixels[(VectorY-40)*Width+VectorX+30]==0x16344c);
    assert(!pixels[(VectorY+40)*Width+VectorX+30]);
    s.time=1250;
    s.valid=0;
    s.value[RPM]=7900;
    put(&s,BOOST,10);
    trail.observe(1200,true,.06,-.08);
    drive.observe(s,trail);
    assert(drive.engine[RPM].value==6120 && drive.engine[BOOST].value==15);
    assert(std::abs(drive.reach[gm::sector(.3,-.4)]-.5)<1e-9);
    trail.observe(1300,true,1,1);
    s.time=1600;
    drive.observe(s,trail);
    assert(drive.left.value==.3 && drive.accel.value==.07); // Stale input.
    s.time=3613000;
    s.valid=0;
    drive.observe(s,trail);
    assert(drive.seconds(s.time)==3612 && drive.engine[OIL].value==95);
    for(auto mode:{Psi,Bar,KPa}) {
        Settings opts;
        opts.temperature=Fahrenheit;
        opts.boost=mode;
        drawDrive(out,drive,s.time,opts);
        drawDirection(out,drive);
        assert(!out.missingGlyph);
    }
    trail.observe(s.time,true,2,0);
    drive.reset(s.time+1);
    ++s.time;
    drive.observe(s,trail);
    assert(!drive.combined.valid && !drive.engine[RPM].valid && drive.seconds(s.time)==0);
    for(auto g:drive.reach) assert(g==0);
    trail.observe(++s.time,true,0,0);
    drive.observe(s,trail);
    assert(drive.combined.valid && drive.combined.value==0);
}

// Synthetic dashboard views only. Do not open a diagnostic channel.
#include "driving.h"
#include <cassert>
#include <cstring>

using namespace suprapro;

static void stints() {
    TrackStint stint;
    Telemetry engine;
    auto sample=[&](unsigned ch,unsigned sent,double celsius) {
        engine.update(ch,sent,sent+5,{Diag::kOk,celsius,true});
        stint.observe(engine.view(sent+5));
    };
    sample(OIL,90,135);
    assert(!stint.started && !stint.oil.valid);
    stint.start(100);
    stint.observe(engine.view(105)); // A fresh reading can predate this stint.
    assert(!stint.oil.valid);
    sample(OIL,110,80);
    sample(COOLANT,150,89);
    sample(OIL,180,79);
    auto repeat=engine.view(200);
    repeat.s.value[OIL]=99;
    stint.observe(repeat); // Same request timestamp, never a new peak.
    stint.start(300);
    assert(stint.active && stint.begin==100 && !stint.interrupted);
    assert(stint.oil.celsius==80 && stint.coolant.celsius==89);
    sample(OIL,1100,91);
    assert(stint.seconds(2100)==2);
    stint.observe(engine.view(6200));
    assert(stint.interrupted && stint.active && stint.oil.celsius==91);
    stint.end(6300);
    sample(COOLANT,6700,97);
    assert(!stint.active && stint.seconds(8500)==6 && stint.coolant.celsius==89);
    stint.start(9000);
    assert(!stint.interrupted && !stint.oil.valid && !stint.coolant.valid);
    sample(OIL,9010,-12);
    assert(stint.oil.valid && stint.oil.celsius==-12);
    stint.observe(engine.view(8000));
    assert(!stint.active && stint.interrupted && !stint.seconds(8450));
}

static uint32_t pixels[Width*Height];
static uint32_t trackFrame[Width*Height];

static void ranges() {
    snapshot s={};
    Settings opts;
    for(auto unit:{Psi,Bar,KPa}) for(int top:{15,20,25,30,40}) {
        opts.boost=unit;
        assert(opts.scale.set(top,0));
        const BoostRange range=opts.scale.range(unit);
        const double factor=pressure(1,unit);
        put(&s,BOOST,range.low/factor-.01);
        assert(!strcmp(driving::boostOverflow(s,opts),"BELOW SCALE"));
        put(&s,BOOST,range.low/factor+.01);
        assert(!driving::boostOverflow(s,opts));
        put(&s,BOOST,range.high/factor-.01);
        assert(!driving::boostOverflow(s,opts));
        put(&s,BOOST,range.high/factor+.01);
        assert(!strcmp(driving::boostOverflow(s,opts),"ABOVE SCALE"));
        s.valid=0;
        assert(!driving::boostOverflow(s,opts));
    }
    opts.boost=Psi;
    put(&s,BOOST,40);
    assert(!driving::boostOverflow(s,opts));
    put(&s,BOOST,-5);
    assert(!driving::boostOverflow(s,opts));
}

static void layouts() {
    const uint64_t air=BIT(INTAKE)|BIT(OUTSIDE),fluids=BIT(OIL)|BIT(COOLANT);
    assert(visibleInstruments(DailyPage,false)==(air|fluids));
    assert(visibleInstruments(SportPage,false)==(BIT(BOOST)|BIT(RPM)|BIT(PEDAL)|BIT(SPEED)));
    assert(visibleInstruments(TrackPage,false)==(fluids|BIT(PRESSURE)|BIT(INTAKE)|BIT(RPM)));

    Canvas out(pixels);
    Feeds feeds;
    Settings opts;
    Tyres tyres;
    View v(100);
    TrackStint stint;
    char label[24];
    driving::Wheels wheels={v.s,opts,tyres};
    assert(!strcmp(wheels.state(label),"WAITING"));
    auto paint=[&]() {
        out.box(0,0,Width,Height,bg);
        drawDaily(out,v,opts,tyres);
        out.box(0,0,Width,426,bg);
        drawSport(out,v,opts,feeds);
        out.box(0,0,Width,426,bg);
        drawTrack(out,v,opts,tyres,stint,false);
        memcpy(trackFrame,pixels,sizeof pixels);
        out.box(0,0,Width,426,bg);
        drawTrack(out,v,opts,tyres,stint,true);
        // Live readings cannot change position or precision on Pit entry.
        for(int y=70;y<255;++y)
            assert(!memcmp(pixels+y*Width,trackFrame+y*Width,Width*sizeof *pixels));
        for(int i=426*Width;i<Height*Width;++i) assert(pixels[i]==bg);
        assert(!out.missingGlyph);
    };
    paint();
    const uint8_t status[]={0,0,0x20,0,0},pressure[]={1,86,1,84,1,94,1,92},temp[]={0,72,0,74,0,81,0,84};
    tyres.observeCdsUnits(150,3,1);
    tyres.observe(160,Tyres::Status,status,sizeof status);
    tyres.observe(170,Tyres::Pressure,pressure,sizeof pressure);
    v.s.time=200;
    tyres.apply(v.s);
    assert(!strcmp(wheels.state(label),"PARTIAL"));
    paint();
    tyres.observe(200,Tyres::Temperature,temp,sizeof temp);
    tyres.apply(v.s);
    assert(!*wheels.state(label));
    stint.start(200);
    for(auto digits:{111,181,888}) {
        for(auto ch:{RPM,SPEED,PRESSURE,OIL,COOLANT,INTAKE,OUTSIDE}) {
            put(&v.s,ch,ch==PRESSURE?digits:ch==RPM?digits*10:ch==SPEED?digits/10.:88);
            v.info.at[ch]=v.s.time;
        }
        put(&v.s,BOOST,-1.4);
        put(&v.s,PEDAL,100);
        stint.observe(v);
        for(auto units:{Psi,Bar,KPa}) {
            opts.boost=opts.tyres=opts.oil=units;
            opts.temperature=units==Bar?Fahrenheit:Celsius;
            opts.speed=units==Bar?Mph:Kmh;
            paint();
        }
        ++v.s.time;
    }
    v.s.time=3800;
    tyres.observe(v.s.time,Tyres::Status,status,sizeof status);
    tyres.observe(v.s.time,Tyres::Temperature,temp,sizeof temp);
    tyres.apply(v.s);
    assert(!strcmp(wheels.state(label),"HELD 3 s"));
    assert(wheels.held(Tyres::Pressure) && !wheels.held(Tyres::Temperature));
    paint();
    v.s.time=35000;
    tyres.apply(v.s);
    assert(!strcmp(wheels.state(label),"UNAVAILABLE") && !(v.s.valid&WHEEL_BITS));
    paint();
}

int main() {
    stints();
    ranges();
    layouts();
    puts("Passed Daily, Sport, Track and Pit layout, wheel age and stint tests");
}

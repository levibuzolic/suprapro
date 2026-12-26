// Host-only replay of decoded samples. No Live worker, SDK client or device I/O.
#include "live.h"
#include <cstdio>
#include <iostream>
#include <string>
using namespace suprapro;

static uint32_t pixels[Width*Height];
static bool render(const View &view, LivePage page,const Session &stats) {
    if(!drawLive(pixels,view,page,Settings(),stats)) return false;
    Canvas canvas(pixels);
    // Replace the in-car exit hint and make provenance explicit on every frame.
    canvas.box(920,427,360,53,surface);
    char stamp[48];
    snprintf(stamp,sizeof stamp,"REPLAY   %llu ms",(unsigned long long)view.s.time);
    canvas.text(stamp,1256,453,20,amber,Right);
    return !canvas.missingGlyph && fwrite(pixels,sizeof pixels,1,stdout)==1;
}

int main() {
    Telemetry data;
    Session stats;
    // Match the Python driver's order. Convert km/h to the snapshot's internal mph.
    const unsigned channels[]={BOOST,RPM,PEDAL,AFR,SPEED,PRESSURE,OIL,COOLANT,TRANS,INTAKE,OUTSIDE};
    static_assert(sizeof channels/sizeof channels[0]==InstrumentCount,"Check replay channel list");
    std::string action;
    uint64_t now;
    while(std::cin>>action>>now) {
        if(action=="frame") {
            const View view=data.view(now);
            for(int i=0;i<LivePages;i++) if(!render(view,LivePage(i),stats)) return 1;
            continue;
        }
        unsigned index;
        uint64_t sent;
        double value;
        std::string route;
        if(!(std::cin>>sent>>index>>value>>route) || index>=InstrumentCount) return 1;
        auto ch=channels[index];
        auto status=action=="busy"?Diag::kBusy:action=="timeout"?Diag::kTimeout:Diag::kOk;
        if(ch==SPEED) value/=1.609344;
        stats.update(ch,sent,now,{status,value,action=="sample"});
        data.update(ch,sent,now,{status,value,action=="sample"},
                    route=="most"?Diag::kViaMost:Diag::kViaGateway);
    }
    return std::cin.eof()?0:1;
}

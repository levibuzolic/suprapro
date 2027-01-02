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
    // Match the synthetic gallery label and replace the entire live source strip.
    canvas.box(0,454,205,26,surface);
    canvas.text("SIMULATED",18,465,16,amber);
    canvas.box(LiveTabsEnd,427,Width-LiveTabsEnd,53,surface);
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
            for(auto page:{OverviewPage,SprintPage,SignalsPage,SessionPage}) if(!render(view,page,stats)) return 1;
            continue;
        }
        unsigned index;
        uint64_t sent;
        double value;
        std::string route;
        if(!(std::cin>>sent>>index>>value>>route) || index>=InstrumentCount) return 1;
        auto ch=channels[index];
        if(ch==SPEED) value/=1.609344;
        Reading reading{Diag::kOk,value,action=="sample"};
        if(action=="busy") reading.status=Diag::kBusy;
        else if(action=="timeout") reading.status=Diag::kTimeout;
        else if(action=="no_match") {
            reading.status=Diag::kTimeout;
            reading.issue=Issue::NoMatch;
        } else if(action=="out_of_range") reading.issue=Issue::OutOfRange;
        else if(action=="bad_length") reading.issue=Issue::BadLength;
        else if(action=="rejected") reading.issue=Issue::Rejected;
        else if(action!="invalid" && action!="sample") return 1;
        stats.update(ch,sent,now,reading);
        data.update(ch,sent,now,reading,
                    route=="most"?Diag::kViaMost:Diag::kViaGateway);
    }
    return std::cin.eof()?0:1;
}

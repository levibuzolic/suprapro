// Synthetic parked checks only. The renderer never contacts a vehicle.
#include "check_overlay.h"
#include "source_strip.h"
#include <cassert>
#include <climits>

using namespace suprapro;
static uint32_t pixels[Width*Height];
static uint32_t reference[Width*426];

static void capture(const char *path,bool done) {
    View view(1000);
    view.fresh=InstrumentCount;
    view.status="DME connected";
    StripView strip;
    strip.version="b26";
    strip.eth=strip.cds=strip.most=Activity::Fresh;
    strip.hz=18;
    Canvas out(pixels);
    liveFooter(out,view,done?DailyPage:TrackPage,TravelTest{},false,strip);
    out.box(0,454,205,26,surface);
    out.text("SIMULATED",18,465,16,amber);
    assert(!out.missingGlyph);
    assert(drawCheck(pixels,done?5:2,done?0:40,done?1:0,3,done?1:0,true,done));
    FILE *file=fopen(path,"wb");
    assert(file && fwrite(pixels,sizeof pixels,1,file)==1 && !fclose(file));
}

int main() {
    const unsigned footer=Width*426,end=Width*Height;
    std::fill(pixels,pixels+end,0x123456u);
    assert(!drawCheck(nullptr,0,60,0,1,0,false,false));
    for(unsigned phase=0;phase<6;++phase) {
        for(unsigned input=0;input<4;++input) {
            assert(drawCheck(pixels,phase,60-10*phase,0,UINT_MAX,0,input&1,input&2));
            assert(pixels[148*Width+390+143*phase]==blue);
        }
    }
    assert(drawCheck(pixels,5,0,0,1,0,false,false));
    assert(drawCheck(pixels,UINT_MAX,UINT_MAX,UINT_MAX,0,-1,false,false));
    for(unsigned result=1;result<=4;++result) {
        for(int saved=-1;saved<=1;++saved) {
            assert(drawCheck(pixels,result,0,result,42,saved,true,true));
            if(saved!=-1) assert(!std::equal(reference,reference+footer,pixels));
            std::copy(pixels,pixels+footer,reference);
        }
    }
    for(unsigned i=footer;i<end;++i) assert(pixels[i]==0x123456u);
    capture("live-check.bgra",false);
    capture("live-check-done.bgra",true);
    puts("Passed parked check phases, controller inputs, report states and footer isolation");
}

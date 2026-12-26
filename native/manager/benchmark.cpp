// Host only. No app lifecycle, diagnostics client, presentation or file output.
#include "demo.h"
#include "live.h"
#include <algorithm>
#include <chrono>
#include <cstdio>

using namespace suprapro;
using Clock=std::chrono::steady_clock;
enum { Warmup=20, Samples=200, Total=Pages+LivePages };
static uint32_t pixels[Width*Height];

int main() {
    Demo demo;
    Telemetry synthetic;
    Session stats;
    double times[Total][Samples];
    unsigned hashes[Total]={};
    for(int frame=0;frame<Warmup+Samples;frame++) {
        demo.elapsed=1000+50*frame;
        // Supply a different channel each frame. All eleven are fresh after warmup.
        const unsigned ch=instruments[frame%InstrumentCount];
        const auto input=preview::drive(demo.elapsed*.0008,preview::Drive,demo.elapsed);
        stats.update(ch,demo.elapsed-25,demo.elapsed,{Diag::kOk,input.value[ch],true});
        synthetic.update(ch,demo.elapsed-25,demo.elapsed,{Diag::kOk,input.value[ch],true},Diag::kViaGateway);
        const View view=synthetic.view(demo.elapsed);
        if(frame>=Warmup && view.fresh!=InstrumentCount) return 1;
        for(int page=0;page<Total;page++) {
            demo.page=page;
            auto start=Clock::now();
            bool ok=page<Pages?demo.draw(pixels):drawLive(pixels,view,LivePage(page-Pages),Settings(),stats);
            auto end=Clock::now();
            if(!ok) return 1;
            if(frame<Warmup) continue;
            times[page][frame-Warmup]=std::chrono::duration<double,std::milli>(end-start).count();
            // Sample a grid after timing so runs can check for equal workloads.
            for(int y=8;y<Height;y+=16)
                for(int x=8;x<Width;x+=16)
                    hashes[page]=(hashes[page]^pixels[y*Width+x])*16777619u;
        }
    }
    puts("mode,page,frames,p50_ms,p95_ms,grid_hash");
    for(int page=0;page<Total;page++) {
        auto row=times[page];
        std::sort(row,row+Samples);
        auto percentile=[&](int p) { return row[(Samples*p+99)/100-1]; };
        const char *name=page<Pages?tabNames[page]:liveNames[page-Pages];
        printf("%s,%s,%d,%.4f,%.4f,%08x\n",page<Pages?"demo":"live",name,Samples,
               percentile(50),percentile(95),hashes[page]);
    }
}

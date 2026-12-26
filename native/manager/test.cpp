#include "demo.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <chrono>
using namespace suprapro;
static uint32_t pixels[Width*Height],saved[Width*Height];
int main() {
    // Small dial for Manager's launcher, using the dashboard primitives.
    Canvas icon(pixels);
    icon.box(0,0,256,256,surface);
    icon.arc(128,133,97,135,405,18,track,Round);
    icon.arc(128,133,97,135,313,18,red,Round);
    for(int i=0;i<10;i++) icon.tick(128,133,135+30*i,69,79,5,muted);
    icon.line(128,133,177,81,10,ink,true);
    icon.box(113,118,30,30,ink,15);
    icon.text("SP",128,202,30,ink,Centre);
    FILE *badge=fopen("badge.bgra","wb");
    assert(badge);
    for(int y=0;y<256;y++) assert(fwrite(pixels+y*Width,4,256,badge)==256);
    assert(!fclose(badge));
    Demo demo;
    demo.turn(-1);
    assert(demo.page==Pages-1);
    demo.turn(1);
    assert(demo.page==0);
    Settings mixed;
    mixed.temperature=Fahrenheit;
    mixed.speed=Mph;
    mixed.boost=Bar; mixed.tyres=Bar; mixed.oil=KPa;
    for(int i=0;i<Pages;i++,demo.turn(1)) {
        demo.elapsed=1000;
        assert(demo.draw(pixels));
        for(int x=0;x<Width;x++) {
            bool selected=x>=TabLeft+i*TabWidth && x<TabLeft+(i+1)*TabWidth;
            assert((pixels[(TabTop+1)*Width+x]==red)==selected);
        }
        memcpy(saved,pixels,sizeof pixels);
        assert(demo.draw(pixels) && !memcmp(pixels,saved,sizeof pixels));
        char name[48];
        snprintf(name,sizeof name,"manager-%d.bgra",i+1);
        FILE *out=fopen(name,"wb");
        assert(out && fwrite(pixels,sizeof pixels,1,out)==1 && !fclose(out));
        demo.elapsed=5625;
        assert(demo.draw(pixels) && memcmp(pixels,saved,sizeof pixels));
        for(auto scene:{preview::Hot,preview::Missing,preview::Stale}) assert(demo.draw(pixels,scene,mixed));
    }
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<10*Pages;i++) {
        demo.elapsed+=50;
        demo.turn(1);
        assert(demo.draw(pixels));
    }
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    printf("Checked %d pages, %.2f ms/frame average on host CPU (no presentation)\n",Pages,ms/(10*Pages));
}

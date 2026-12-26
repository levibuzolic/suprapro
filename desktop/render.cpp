#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "dashboard.h"
#include "factory_tires.h"
#include "home_peaks.h"
#include "boost_arc.h"
#include "topic_screen.h"
#include "shift_points.h"
#include "tire_settings.h"
#include "fullscreen.h"
#include "render.h"
#include "trail.h"
#include "boost_history.h"

namespace preview {
sport::Settings settings;
constexpr int W=topics::WIDTH, H=446;
static_assert(Pages==LAST_PAGE+1);
static topics::DashboardScreen screen;
static drive::Watch history;
static readout::Renderer digits;
static boost_arc::Renderer arc;
static uint32_t canvas[H][W];

void checkAtlasDigits() {
    for(int digit=1;digit<=9;digit++) {
        for(const auto &face:readout::glyphs)
            assert(face[digit].width==face[0].width);
        assert(topics::font[topics::Screen::glyph('0'+digit)].width==
               topics::font[topics::Screen::glyph('0')].width);
    }
}

// Compose in XML order. Host pixels are little-endian RGBA, including alpha.
static void paint(unsigned model,int w,int h,const unsigned char *rows,
                  const unsigned char *palette=nullptr,unsigned color=0) {
    const auto *pos=std::find_if(std::begin(expanded::layout),std::end(expanded::layout),
        [model](auto p){ return p.model==model; });
    assert(pos!=std::end(expanded::layout) && pos->x+w<=W && pos->y+h<=H);
    for(int y=0;y<h;y++) {
        auto *dst=reinterpret_cast<unsigned char*>(&canvas[pos->y+y][pos->x]);
        ++rows; // PNG filter byte
        for(int x=0;x<w;x++,dst+=4) {
            const unsigned char *rgb=rows;
            unsigned alpha;
            unsigned char ink[]={uint8_t(color>>16),uint8_t(color>>8),uint8_t(color)};
            if(palette || color) {
                unsigned k=*rows++;
                rgb=palette?palette+3*k:ink;
                alpha=palette?(k?255:0):k;
            } else {
                alpha=rows[3];
                rows+=4;
            }
            if(alpha) for(int c=0;c<3;c++)
                dst[c]=(rgb[c]*alpha+dst[c]*(255-alpha)+127)/255;
        }
    }
}

static void image(unsigned model,unsigned id) {
    static expanded::Layer layers[152];
    auto &layer=layers[model];
    if(layer.id!=id) {
        const auto *s=expanded::findSprite(id);
        assert(s);
        layer.resize(s->w,s->h);
        unsigned long size=(4*s->w+1)*s->h;
        if(uncompress(layer.rgba,&size,expanded::packed+s->offset+41,s->length-57)) abort();
        layer.id=id;
    }
    paint(model,layer.width,layer.height,layer.rgba);
}

static void label(int index,const char *value,unsigned band=5,bool stale=false) {
    auto row=readout::rows[index];
    if(!digits.rasterize(index,value,band,stale)) abort();
    paint(110+index,row.width,row.height,digits.pixels,nullptr,readout::colors[band]);
}

// Vary the height of successive pulls so old peaks visibly age out.
static double boostPsi(double phase,Scene scene) {
    if(scene==Hot) return 21.5;
    return (26+3*cos(phase/8))*(.5+.5*sin(phase))-8;
}

static snapshot drive(double t,Scene scene,uint64_t now) {
    snapshot s={};
    s.time=now;
    if(scene==Missing) return s;
    const bool hot=scene==Hot;
    double load=.5+.5*sin(t), boost=boostPsi(t,scene);
    put(&s,BOOST,boost); put(&s,RPM,hot?6400:1400+4900*load);
    put(&s,SPEED,(50+68*load)/1.609344); put(&s,PEDAL,hot?100:round(100*load));
    put(&s,BRAKE,round(std::max(0.,33-90*load)));
    put(&s,AFR,14.7-load*2.4); put(&s,PRESSURE,hot?12:35+43*load);
    put(&s,INTAKE,hot?86:33+11*load); put(&s,OUTSIDE,23);
    put(&s,OIL,hot?149:99+5*load); put(&s,COOLANT,hot?127:94);
    put(&s,TRANS,hot?137:78); put(&s,RADIATOR,81);
    put(&s,TURBO_PUMP_TARGET,60); put(&s,TURBO_PUMP_ACTUAL,59);
    put(&s,TURBO_PUMP_CURRENT,3.2); put(&s,RADIATOR_FAN_REQUEST,35); put(&s,MANIFOLD,boost);
    put(&s,PRE_THROTTLE,35+10*load); put(&s,FUEL_TEMP,39); put(&s,FUEL_FLOW,8+25*load);
    put(&s,RAIL_TARGET,2100); put(&s,RAIL_ACTUAL,2050+40*load);
    ignition_sweep sweep={};
    for(int i=0;i<6;i++) {
        put(&s,CYL1+i,12-4*load+.2*i);
        record_cylinder(&sweep,&s,CYL1+i,now);
    }
    put(&s,IGN_OUTPUT,11); put(&s,IGN_ACTUAL,10.8); put(&s,IGN_TARGET,12);
    for(int i=0;i<4;i++) {
        put(&s,FL_P+i*2,34.1+.4*i);
        put(&s,FL_T+i*2,hot?101+i:32+i*3);
    }
    s.updated=s.valid;
    return s;
}

static void overview(const snapshot &s,Scene scene) {
    bool missing=scene==Missing, stale=scene==Stale;
    auto v=s.value;
    auto tires=tires::defaults();
    image(77,5100);
    char buf[48];
    for(int i=0;i<4;i++) {
        int ch=FL_P+2*i;
        unsigned band=tires::temperatureBand(tires,!missing,v[ch+1],true);
        image(79+i,51900+band);
        snprintf(buf,sizeof buf,"%.1f PSI",v[ch]);
        label(8+2*i,missing?"-- PSI":buf,missing?0:5);
        snprintf(buf,sizeof buf,"%.0f^C",v[ch+1]);
        label(9+2*i,missing?"--^C":buf,band,stale);
    }
    arc.render(missing?-1:int(homepeaks::steps(v[BOOST],-14.5038,29.0076,270)));
    paint(70,boost_arc::WIDTH,boost_arc::HEIGHT,arc.raw,boost_arc::palette);
    image(78,51801+homepeaks::steps(21.5,-14.5038,29.0076,90));
    label(1,"21.5",3);
    for(int i=0;i<2;i++) {
        double pct=v[PEDAL+i];
        image(71+i,53000+300*i+(missing?0:1+homepeaks::steps(pct,0,100,297)));
        snprintf(buf,sizeof buf,"%.0f%%",pct);
        label(i?16:18,missing?"--":buf,i?4:1);
    }
    auto lim=limits::current();
    double hot[]={double(lim.oilHotC),double(lim.coolantHotC),double(lim.transHotC)};
    for(int i=0;i<3;i++)
        image(73+i,barcolors::homeFrames(barcolors::current())+
              (missing?0:homepeaks::frame(v[OIL+i],hot[i])));
    image(76,51600+(stale?0:shiftpoints::frame(shiftpoints::defaults(),v[RPM],s.time)));
    for(int ch : {BOOST,AFR,PRESSURE}) {
        snprintf(buf,sizeof buf,"%.1f",v[ch]);
        unsigned band=ch==PRESSURE&&!missing?limits::oilPressure(v[ch],false,0,5):5;
        label(ch==BOOST?0:ch==AFR?2:17,missing?"--":buf,band,stale);
    }
    for(int ch=INTAKE;ch<=TRANS;ch++) {
        unsigned band=ch==INTAKE?limits::intake(v[ch],5):ch==OUTSIDE?
            limits::outside(v[ch],5):limits::fluid(v[ch],hot[ch-OIL]);
        snprintf(buf,sizeof buf,"%.0f^C",v[ch]);
        label(3+ch-INTAKE,missing?"--^C":buf,missing?0:band,stale);
    }
}

// The atlas bakes labels into the background. Move complete instruments
// through the black gutters so glyph strokes and dial geometry stay intact.
static void present(uint32_t *pixels,int page,Layout layout) {
    if(layout==Stock) {
        for(int y=0;y<Height;y++) for(int x=0;x<Width;x++)
            pixels[y*Width+x]=canvas[y*H/Height][x*W/Width];
        return;
    }
    std::fill_n(pixels,Width*Height,0xff000000);
    auto block=[&](int x,int y,int w,int h,int dx,int dy) {
        for(int i=y;i<y+h;i++)
            std::copy_n(canvas[i]+x,w,pixels+(i+dy)*Width+x+dx);
    };
    if(layout==Centered) return block(0,0,W,H,54,17);
    if(page) {
        int split=page==IGNITION_PAGE?806:page==G_METER_PAGE?458:586;
        block(0,0,split,400,36,17);
        block(split,0,W-split,400,72,17);
    } else {
        block(0,0,W,16,54,0);
        block(0,16,411,384,18,17);
        block(411,16,65,384,42,17);
        block(476,16,221,384,66,17);
        block(697,16,W-697,384,90,17);
    }
    block(0,400,W,46,54,34);
}

int footerTab(Layout layout,int x,int y) {
    if(layout==Sport) return sportTab(x,y);
    if(layout==Stock) { x=x*W/Width; y=y*H/Height; }
    else { x-=54; y-=layout==Centered?17:34; }
    for(auto &button:expanded::buttonBounds) {
        auto b=button.standard;
        if(button.id>=350 && button.id<350+Pages && x+24>=b[0] && x+24<b[0]+b[2]
           && y+13>=b[1] && y+13<b[1]+b[3]) return button.id-350;
    }
    return -1;
}

int render(uint32_t *pixels,int page,Layout layout,Scene scene,uint64_t ms) {
    double t=scene==Stale?1.:ms*.0008;
    auto s=drive(t,scene,ms+1000);
    if(layout==Sport) {
        // A minute-long synthetic temperature cycle. Keep the 3 °C wheel
        // offsets visible through the cold, warm and hot transitions.
        if(scene==Drive) {
            double phase=(double(ms)-1000)*6.283185307179586/60000;
            double change=15*sin(phase)+5*(1-cos(phase));
            for(int i=0;i<4;i++) s.value[FL_T+2*i]+=change;
        }
        // Deterministic 20 Hz fixture. Replay a rolling window of source
        // timestamps so pausing and changing layout never adds a sample.
        sport::Trail trail;
        s.time=ms+sport::Trail::Duration;
        if(scene!=Missing && scene!=Stale) {
            for(uint64_t at=ms-ms%50;at<=s.time;at+=50) {
                double phase=(double(at)-sport::Trail::Duration)*.0008;
                trail.observe(at,true,.72*sin(2*phase),.43*cos(phase));
            }
        }
        // Replay a full 30 seconds including the lead-in before launch.
        // A stale fixture has a held reading but no fresh boost samples.
        sport::BoostHistory peak(ms+sport::BoostHistory::Duration);
        if(scene==Drive || scene==Hot) {
            for(uint64_t at=ms-ms%50+50;at<peak.now;at+=50) {
                double phase=(double(at)-sport::BoostHistory::Duration)*.0008;
                peak.sample(at,boostPsi(phase,scene));
            }
            peak.sample(peak.now,s.value[BOOST]);
        }
        sportFrame(pixels,page,scene,s,trail,peak);
        return scene==Missing?-1:int(round(s.value[SPEED]*1.609344));
    }
    for(auto &row:canvas) std::fill_n(row,W,0xff000000);
    if(!page) overview(s,scene);
    static Scene previous=Drive;
    if(previous!=scene) history.reset();
    previous=scene;
    if(scene!=Stale) history.observe(s);
    screen.watch=&history;
    screen.railDifference=topics::Reading(s.value[RAIL_ACTUAL]-s.value[RAIL_TARGET],scene!=Missing);
    screen.select(page,s.time);
    screen.staleChannels=scene==Stale?s.valid:0;
    screen.tankLitres=topics::Reading(37,scene!=Missing);
    screen.boostPeakPsi=21.5;
    gm::View meter={};
    if(scene!=Missing) {
        meter.lateral.set(.72*sin(2*t)); meter.longitudinal.set(.43*cos(t));
        meter.rpm.set(s.value[RPM]); meter.pressure.set(s.value[PRESSURE]);
    }
    screen.render(s,false,s.time,page==G_METER_PAGE?&meter:nullptr);
    if(page) paint(150,W,topics::HEIGHT,screen.raw,topics::palette);
    image(151,screen.footerImage());
    present(pixels,page,layout);
    return scene==Missing?-1:int(round(s.value[SPEED]*1.609344));
}
}

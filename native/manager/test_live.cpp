// Exercise the SDK's actual datagram client with a local fake Manager only.
#include "live.h"
#include "nbt/diag_wire.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/socket.h>
#include <string>
using namespace suprapro;

static uint32_t pixels[Width*Height];
static int peer;
static unsigned sequence=0;

static Reading exchange(Diag &diag,unsigned ch,unsigned raw,int length=0,unsigned status=0,
                        bool wrongId=false,bool negative=false) {
    const scalar &r=*instrument(ch);
    uint8_t wire[NBT_DIAG_WIRE_MAX],reply[]={0x62,uint8_t(r.id>>8),uint8_t(r.id),0,0,0};
    if(wrongId) ++reply[2];
    if(negative) { reply[0]=0x7f; reply[1]=0x22; reply[2]=0x31; length=3; }
    if(r.bytes==2) reply[3]=raw>>8;
    reply[2+r.bytes]=raw;
    int n=nbt_diag_reply_encode(0x12,++sequence,status,NBT_DIAG_VIA_HSFZ,reply,
                                status?0:length?length:3+r.bytes,wire,sizeof wire);
    assert(n>0 && send(peer,wire,n,0)==n);
    Reading result=readInstrument(diag,r);
    auto size=recv(peer,wire,sizeof wire,0);
    nbt_diag_request req;
    assert(size==9 && nbt_diag_request_decode(wire,size,&req)==0);
    assert(req.id==sequence && req.ecu==0x12 && req.size==3 && req.uds[0]==0x22);
    assert(256u*req.uds[1]+req.uds[2]==r.id);
    return result;
}

static void capture(const char *path,const View &v,LivePage page=OverviewPage,
                    const Settings &opts=Settings(),const Session &stats=Session(),
                    const Feeds &feeds=Feeds(),const LiveTrace &trace=LiveTrace(),
                    const TravelTest &test=TravelTest(),const Tyres &tyres=Tyres(),
                    bool overviewTyres=false,const Drive &drive=Drive(),const HealthView &h=HealthView()) {
    Sources fake;
    if(v.fresh) for(unsigned i=0;i<18 && i*50<=v.s.time;i++)
        fake.result(Diag::kViaGateway,v.s.time-(v.s.time<850?v.s.time:850)+i*50,true);
    StripView strip=fake.view(v.s.time,feeds,tyres);
    strip.version="b26";
    TrackStint stint;
    const bool pit=strstr(path,"live-pit")!=nullptr;
    const bool tiles=strstr(path,"-tiles.bgra")!=nullptr;
    if(pit) {
        stint.start(0);
        stint.observe(v);
        stint.end(v.s.time);
    }
    LiveTrace sampleTrace=trace;
    if(page>=DailyPage) {
        for(int i=0;i<60;++i) {
            snapshot sample=v.s;
            sample.time=i*500;
            double t=i/59.;
            for(auto ch:{OIL,COOLANT,TRANS,INTAKE,OUTSIDE,PRESSURE,AFR}) {
                double amplitude=ch==PRESSURE?17:ch==AFR?1.4:ch==OUTSIDE?.5:5;
                sample.value[ch]+=amplitude*(.55*std::sin(9*t+ch)+.2*std::sin(17*t+ch)+.55*t-.4)
                                  *std::min(1.,(1.-t)*8);
            }
            sampleTrace.panels.observe(sample);
        }
    }
    assert(drawLive(pixels,v,page,opts,stats,feeds,sampleTrace,test,tyres,overviewTyres,drive,false,h,strip,stint,pit,tiles));
    if(!strcmp(path,"live-actions.bgra")) {
        Navigation nav(DailyPage);
        nav.open(false);
        nav.turn(-1);
        assert(nav.actions[nav.cursor]==Action::Layout);
        assert(drawActions(pixels,nav,MenuState{}));
    }
    Canvas canvas(pixels);
    canvas.box(0,454,205,26,surface);
    canvas.text("SIMULATED",18,465,16,amber);
    FILE *out=fopen(path,"wb");
    assert(out && fwrite(pixels,sizeof pixels,1,out)==1 && !fclose(out));
}

static void firstSweep() {
    const uint64_t sprint=BIT(BOOST)|BIT(RPM)|BIT(SPEED);
    assert(visibleInstruments(SprintPage,false)==sprint);
    assert(visibleInstruments(OverviewPage,false)==(sprint|BIT(PEDAL)|BIT(PRESSURE)));
    assert(visibleInstruments(OverviewPage,true)==(BIT(BOOST)|BIT(RPM)|BIT(PRESSURE)|BIT(PEDAL)));
    assert(visibleInstruments(CoolingPage,false)==(BIT(RPM)|BIT(OIL)|BIT(PRESSURE)|BIT(COOLANT)|BIT(TRANS)));
    assert(visibleInstruments(FuelPage,false)==(BIT(BOOST)|BIT(RPM)|BIT(INTAKE)|BIT(AFR)|BIT(OUTSIDE)));

    for(int page=0;page<LivePages;++page) for(bool fast:{false,true}) {
        Schedule schedule;
        const uint64_t visible=visibleInstruments(LivePage(page),false);
        const unsigned interval=fast?25:120;
        uint64_t now=0;
        for(unsigned turn=0;turn<InstrumentCount;++turn,now+=interval) {
            const uint64_t before=schedule.seen;
            const scalar *r=schedule.next(now,fast,visible);
            assert(r && !(before&BIT(r->channel)));
            if(visible&~before) assert(visible&BIT(r->channel));
            if(instruments[turn]==SPEED) assert(schedule.seen&BIT(SPEED));
            schedule.complete(r->channel,now,now+(fast?17:100),{Diag::kOk,1,true});
        }
        for(unsigned ch:instruments) assert(schedule.seen&BIT(ch));
        // After startup, changing pages must match the normal scoring
        // exactly, including idle turns and each channel's minimum interval.
        Schedule baseline=schedule;
        for(unsigned turn=0;turn<500;++turn,now+=interval) {
            const uint64_t mask=visibleInstruments(LivePage(turn%LivePages),turn%2);
            const scalar *r=schedule.next(now,fast,mask);
            assert(r==baseline.next(now,fast));
            if(!r) continue;
            for(Schedule *s:{&schedule,&baseline})
                s->complete(r->channel,now,now+(fast?17:100),{Diag::kOk,1,true});
        }
    }

    // Five core turns interleaved with four detail turns, 100 ms per
    // reply plus 20 ms pause. An RPM read at launch expires after 1,000 ms.
    for(auto page:{CoolingPage,FuelPage}) {
        Schedule detail;
        Telemetry data;
        const uint64_t visible=visibleInstruments(page,false);
        for(unsigned now=0;now<=960;now+=240) {
            const scalar *r=detail.next(now,false,visible);
            data.update(r->channel,now,now+100,{Diag::kOk,1,true});
        }
        assert((data.view(1100).s.valid&visible)==visible);
    }

    // Keep switching between pages that share RPM and both hide speed.
    // All eleven must receive a turn. Speed can be brought forward only.
    Schedule rotating;
    for(unsigned i=0;i<InstrumentCount;++i) {
        const uint64_t before=rotating.seen;
        const uint64_t mask=visibleInstruments(i%2?CoolingPage:FuelPage,false);
        const scalar *r=rotating.next(i*120,false,mask);
        assert(r && !(before&BIT(r->channel)));
        if(instruments[i]==SPEED) assert(rotating.seen&BIT(SPEED));
    }

    Schedule changing;
    assert(changing.next(0,false,sprint)->channel==BOOST);
    changing.complete(BOOST,0,20,{Diag::kBusy});
    assert(!changing.next(319,false,BIT(SPEED)));
    assert(changing.next(320,false,BIT(SPEED))->channel==SPEED);
    changing.complete(SPEED,320,340,{Diag::kOk,0,false,Issue::Rejected});
    assert(changing.next(370,false,sprint)->channel==RPM);
    assert(changing.due[SPEED]==5340);
}

// A virtual clock keeps multi-minute timing tests independent of host load.
// Sample every 50 ms like the display, including time spent awaiting replies.
static void replay(unsigned latency) {
    Schedule schedule;
    Telemetry data;
    unsigned pedalGap=0,afrGap=0;
    uint64_t previous[CHANNELS]={},nextFrame=0;
    unsigned reads[CHANNELS]={},frames=0,boost=0,all=0,longest=0;
    for(uint64_t now=0;now<120000;) {
        const scalar *r=schedule.next(now);
        if(!r) { now+=RequestGap; continue; }
        unsigned ch=r->channel;
        if(reads[ch]++) {
            assert(now-previous[ch]>=r->interval);
            if(now>10000 && ch==PEDAL) pedalGap=std::max(pedalGap,unsigned(now-previous[ch]));
            if(now>10000 && ch==AFR) afrGap=std::max(afrGap,unsigned(now-previous[ch]));
            if(ch==BOOST && now>10000 && now-previous[ch]>longest)
                longest=unsigned(now-previous[ch]);
        }
        previous[ch]=now;
        uint64_t received=now+latency;
        while(nextFrame<received) {
            if(nextFrame>=10000) {
                View v=data.view(nextFrame);
                ++frames;
                if(v.s.valid&BIT(BOOST)) ++boost;
                if(v.fresh==InstrumentCount) ++all;
                assert(v.peak.valid==bool(v.s.valid&BIT(BOOST)));
                for(unsigned id:instruments)
                    if(v.s.valid&BIT(id)) assert(nextFrame-v.info.at[id]<=lifetime(id));
            }
            nextFrame+=50;
        }
        schedule.complete(ch,now,received,{Diag::kOk,1,true});
        data.update(ch,now,received,{Diag::kOk,1,true},Diag::kViaMost);
        unsigned pause=replyPause(now,received);
        assert(pause>=20 && received+pause>=now+RequestGap);
        now=received+pause;
    }
    for(unsigned id:instruments) assert(reads[id]>10);
    assert(frames>2000 && boost>0);
    if(latency<=100) assert(all==frames && longest<=850 && pedalGap<=850 && afrGap<=850);
    if(latency==50) assert(pedalGap<=490 && afrGap<=490);
    printf("Max pedal %u ms, AFR %u ms. ",pedalGap,afrGap);
    if(latency==300) assert(boost<frames && longest<=3500);
    printf("Synthetic %u ms replies: boost fresh %u/%u frames, all fresh %u, longest boost gap %u ms\n",
           latency,boost,frames,all,longest);
}

static void recovery() {
    // The left edge of the first dashboard tab is the tightest footer.
    Telemetry engine;
    for(const char *status:{"Waiting for engine","DME connected","Reconnecting"}) {
        View v=engine.view(0);
        v.status=status;
        Canvas canvas(pixels);
        liveFooter(canvas,v,OverviewPage,TravelTest{},false);
        assert(!canvas.missingGlyph);
        for(int y=428;y<Height;++y)
            for(int x=LiveTabLeft-8;x<LiveTabLeft;++x)
                assert(pixels[y*Width+x]==surface);
    }
    Schedule worker;
    assert(worker.retry(Diag::kNoChannel) && worker.retry(Diag::kNoChannel));
    assert(worker.retry(Diag::kOk));
    assert(worker.retry(Diag::kNoChannel) && worker.retry(Diag::kNoChannel));
    assert(!worker.retry(Diag::kNoChannel));
    assert(!worker.retry(Diag::kRefused) && !worker.retry(Diag::kCancelled));
    Schedule schedule;
    schedule.complete(RPM,100,200,{Diag::kOk});
    schedule.complete(BOOST,250,500,{Diag::kBusy});
    assert(schedule.due[RPM]==5200 && schedule.due[BOOST]==800);
    assert(!schedule.next(799) && schedule.next(800));
    for(auto error:{Diag::kNoChannel,Diag::kNoRoute,Diag::kRefused}) {
        Telemetry data;
        data.update(BOOST,1000,1050,{Diag::kOk,15,true},Diag::kViaGateway);
        assert(data.view(2000).peak.valid && !data.view(2001).peak.valid);
        data.update(RPM,2200,2300,{error,0,false});
        View lost=data.view(2300);
        assert(!lost.s.valid && !lost.info.sampled && !lost.peak.valid);
        data.update(BOOST,5000,5300,{Diag::kOk,3,true},Diag::kViaMost);
        View back=data.view(5300);
        assert(back.fresh==1 && back.peak.valid && back.peak.psi==3);
        assert(back.info.route==Diag::kViaMost && back.info.latency==300);
    }
    Telemetry data;
    data.update(BOOST,5000,5300,{Diag::kOk,3,true});
    data.update(BOOST,6000,7001,{Diag::kOk,28,true});
    assert(!data.view(7001).peak.valid);
    data.update(BOOST,7100,7101,{Diag::kOk,2,true});
    assert(data.view(7101).peak.psi==3);
    // Fill and wrap the history, then expire the maximum at exactly 30 s.
    for(unsigned i=0;i<=700;i++) {
        uint64_t t=8000+i*RequestGap;
        data.update(BOOST,t,t,{Diag::kOk,i==100?18.:4.,true});
        if(i==699) assert(data.view(t).peak.psi==18);
        if(i==700) assert(data.view(t).peak.psi==4);
    }
}

static void sourceDiagnostics() {
    Feeds f;
    Telemetry engine;
    engine.update(SPEED,1000,1010,{Diag::kOk,0,true});
    engine.update(RPM,1150,1160,{Diag::kOk,1500,true});
    f.observe(1100,2,feedNames[2],R"({"speedActual":18})");
    f.observe(1100,2,feedNames[1],R"({"RPMSpeed":2200})");
    const View view=engine.view(1200);
    const SourceComparison data(f,view);
    assert(data.fromCds==BIT(SPEED) && data.speedConflict);
    assert(data.selected.value[RPM]==1500 && data.selected.value[SPEED]>0);
    assert(view.s.value[SPEED]==0); // Sources must not rewrite Signals.
    f.observe(1100,2,feedNames[4],R"({"brakeContact":47})");
    f.observe(1100,2,feedNames[3],R"({"acceleration":{"lateral":1}})");
    f.observe(1150,3,feedNames[3],R"({"acceleration":{"lateral":1}})");
    Canvas canvas(pixels);
    drawFeeds(canvas,f,view);
    assert(!canvas.missingGlyph);
    const SourceComparison expired(f,engine.view(2351));
    assert(!expired.speedConflict && !(expired.selected.valid&BIT(SPEED)));
    Health h;
    h.begin(0,FeedsPage,false);
    h.observe(f,view.s,view.fresh);
    h.observe(f,snapshot{},0);
    h.observe(f,view.s,view.fresh);
    h.sample(RPM,1000,1100,{Diag::kTimeout,0,false,Issue::NoMatch});
    h.sample(SPEED,1100,1150,{Diag::kOk,0,false,Issue::OutOfRange});
    h.sample(RPM,1200,2250,{Diag::kOk,1000,true});
    HealthView summary=h.summary(2351,"Saved locally");
    assert(summary.lost==1 && summary.recovered==1 && summary.noMatch==1);
    assert(summary.invalid==1 && summary.late==1 && !summary.timeouts);
    drawHealth(canvas,summary);
    assert(!canvas.missingGlyph);
}

static void healthDetails(Diag &diag) {
    Health h;
    for(unsigned raw:{0u,1u,2047u,2048u,8191u,8192u,65534u,65535u})
        h.sample(AFR,100,110,exchange(diag,AFR,raw));
    h.sample(AFR,120,130,exchange(diag,AFR,4096,4));
    assert(h.row[AFR].valid==2 && h.row[AFR].invalid==7);

    const scalar &pump=*auxiliaryInstrument(TURBO_PUMP_ACTUAL);
    const scalar &target=*auxiliaryInstrument(TURBO_PUMP_TARGET);
    uint8_t data[13]={};
    data[2]=0xff;
    h.sample(pump.channel,140,150,decodeAuxiliary(pump,data,sizeof data));
    h.sample(pump.channel,160,170,decodeAuxiliary(pump,data,12));
    h.sample(target.channel,180,190,decodeAuxiliary(target,data,2));
    assert(h.row[TURBO_PUMP_ACTUAL].valid==1 && h.row[TURBO_PUMP_CURRENT].invalid==2);
    auto view=h.summary(200,"");
    assert(view.core==1 && view.detail==1 && view.untested==17 &&
           view.unavailable==2 && !view.unsupported);
    data[2]=0;
    h.sample(pump.channel,200,210,decodeAuxiliary(pump,data,sizeof data));
    assert(h.row[TURBO_PUMP_CURRENT].valid==1);

    Reading rejection={Diag::kOk,0,false,Issue::Rejected};
    rejection.negativeCode=0x11;
    h.sample(BOOST,220,230,rejection);
    h.sample(RPM,240,250,exchange(diag,RPM,0,0,0,false,true));
    view=h.summary(260,"");
    assert(view.detail==2 && view.untested==15 && view.unsupported==1 && view.unavailable==2);
    h.sample(RPM,260,270,rejection); // A mixed history is inconclusive even if 0x11 was last.
    view=h.summary(280,"");
    assert(view.unsupported==1 && view.unavailable==2 && view.rejected==3);

    FILE *f=tmpfile();
    assert(f);
    h.write(f,280,true,Tyres());
    rewind(f);
    std::string report;
    char line[256];
    while(fgets(line,sizeof line,f)) report+=line;
    fclose(f);
    for(const char *key:{"afr.out_of_range\t6","afr.zero\t1","afr.all_ones\t1",
                         "afr.below_range\t2","afr.above_range\t2","afr.bad_length\t1",
                         "pump.current_unavailable\t1","pump.feedback_bad_length\t1",
                         "pump.target_bad_length\t1","unsupported_service.boost\t1",
                         "unsupported_service.rpm\t1","unsupported_service.afr\t0"})
        assert(report.find(std::string("metric\t")+key+"\n")!=std::string::npos);
}

static void pageTiming() {
    Health h;
    h.begin(100,OverviewPage,true);
    const Reading ok{Diag::kOk,27,true};
    h.sample(BOOST,100,120,ok);
    h.sample(BOOST,225,245,ok);
    h.switchTo(300,CoolingPage);
    h.sample(BOOST,290,310,ok); // spans the page change
    h.sample(BOOST,320,340,ok);
    h.sample(BOOST,550,570,{Diag::kTimeout});
    h.sample(BOOST,820,840,ok);
    h.switchTo(900,OverviewPage);
    h.sample(BOOST,920,940,ok);
    h.sample(BOOST,1045,1065,ok);
    const auto &overview=h.refresh[OverviewPage][0],&cooling=h.refresh[CoolingPage][0];
    assert(overview.valid==4 && overview.intervals==2 && overview.hz()==8. && overview.maxGapMs==125);
    assert(cooling.valid==2 && cooling.hz()==2. && cooling.maxGapMs==500);
    assert(h.durationMs(OverviewPage,1100)==400 && h.durationMs(CoolingPage,1100)==600);
    assert(h.row[BOOST].valid==7 && !h.refresh[CoolingPage][1].hz());
}

int main() {
    firstSweep();
    pageTiming();
    assert(replyPause(10,10)==50 && replyPause(10,35)==25 && replyPause(10,100)==20);
    for(unsigned ms:{0u,25u,50u,75u,100u,150u,300u}) replay(ms);
    recovery();
    alarm(10);
    unsetenv("NBT_DIAG_FD");
    for(auto key:{"NBT_SETTING_TRANSPORT","NBT_SETTING_REPORTS","NBT_SETTING_REQUESTS","NBT_SETTING_DIAGNOSTICS","NBT_SETTING_FIRST","NBT_SETTING_SPEED","NBT_SETTING_TEMPERATURE",
                  "NBT_SETTING_TYRES","NBT_SETTING_OVERVIEW","NBT_SETTING_OIL","NBT_SETTING_BOOST","NBT_SETTING_BOOST_MAX"}) unsetenv(key);
    auto defaults=LiveOptions::load();
    assert(defaults.first==DailyPage && defaults.units.temperature==Celsius &&
           defaults.units.speed==Kmh && defaults.units.boost==Psi && defaults.units.oil==Psi &&
           !defaults.overviewTyres && defaults.units.tyres==Psi && defaults.units.scale.maximum==15);
    Live missing;
    missing.start();
    for(int i=0;i<3;++i) {
        assert(missing.draw(pixels) && pixels[427*Width+LiveTabLeft+(LiveTabsEnd-LiveTabLeft)/3*i]==red);
        missing.turn(1);
    }
    missing.press();
    missing.turn(3);
    missing.press(); // Diagnostics
    for(int i=0;i<6;++i) {
        assert(missing.draw(pixels) && pixels[427*Width+LiveTabLeft+(LiveTabsEnd-LiveTabLeft)/6*i]==red);
        missing.turn(1);
    }
    missing.press();
    assert(missing.back() && !missing.back());
    Navigation basic(FeedsPage);
    basic.turn(-1);
    assert(basic.page==HealthPage);
    Navigation expert(ManualPage,true);
    expert.turn(-1);
    assert(expert.page==TravelPage);
    expert.turn(-1);
    assert(expert.page==ManualPage);
    for(int i=0;i<LivePages;++i) {
        Navigation n(LivePage(i),true);
        n.turn(1);
        n.turn(-1);
        assert(n.page==i);
        n.open(true);
        assert(n.actions[0]==Action::Return && n.actions[1]==Action::Stop && n.actions[2]==Action::Mark);
        assert(n.count<=10);
        n.turn(-1);
        assert(n.actions[n.cursor]==Action::Parked);
    }
    // Layout state survives page changes. The longest possible menu fits.
    Navigation trackMenu(TrackPage,true);
    trackMenu.open(true);
    assert(trackMenu.count==10 && trackMenu.actions[8]==Action::Layout);
    trackMenu.turn(8);
    assert(drawActions(pixels,trackMenu,MenuState{}));
    Sources link;
    Feeds stripFeeds;
    Tyres wheels;
    link.result(Diag::kViaGateway,100,true);
    link.result(Diag::kViaGateway,110,false);
    assert(link.view(1099,stripFeeds,wheels).hz==1);
    assert(link.view(1100,stripFeeds,wheels).eth==Activity::Late);
    link.result(Diag::kViaMost,1101,true);
    auto strip=link.view(1101,stripFeeds,wheels);
    assert(strip.hz==1 && strip.eth==Activity::Idle && strip.most==Activity::Fresh);
    assert(link.view(2101,stripFeeds,wheels).hz==0);
    volatile sig_atomic_t flag=0;
    missing.guard(&flag);
    flag=1;
    missing.foreground(2102,false);
    assert(!flag && missing.draw(pixels));
    assert(!defaults.advanced && !defaults.grouped && defaults.transport==EngineConnection::Manager);
    for(auto value:{"manager","unknown"}) {
        setenv("NBT_SETTING_TRANSPORT",value,1);
        auto opts=LiveOptions::load();
        assert(opts.transport==EngineConnection::Manager && !opts.grouped);
    }
    setenv("NBT_SETTING_TRANSPORT","fallback",1);
    assert(LiveOptions::load().transport==EngineConnection::Fallback && LiveOptions::load().grouped);
    setenv("NBT_SETTING_TRANSPORT","most",1);
    assert(LiveOptions::load().transport==EngineConnection::Most && LiveOptions::load().grouped);
    setenv("NBT_SETTING_DIAGNOSTICS","extended",1);
    setenv("NBT_SETTING_REQUESTS","single",1);
    assert(LiveOptions::load().advanced && !LiveOptions::load().grouped);
    unsetenv("NBT_SETTING_DIAGNOSTICS");
    unsetenv("NBT_SETTING_REQUESTS");
    unsetenv("NBT_SETTING_TRANSPORT");
    setenv("NBT_SETTING_FIRST","sprint",1);
    setenv("NBT_SETTING_SPEED","mph",1);
    setenv("NBT_SETTING_TEMPERATURE","fahrenheit",1);
    setenv("NBT_SETTING_OIL","kpa",1);
    setenv("NBT_SETTING_BOOST","bar",1);
    setenv("NBT_SETTING_BOOST_MAX","25",1);
    setenv("NBT_SETTING_TYRES","kpa",1);
    setenv("NBT_SETTING_OVERVIEW","tyres",1);
    auto prefs=LiveOptions::load();
    assert(prefs.overviewTyres && prefs.units.tyres==KPa);
    assert(prefs.first==SprintPage && prefs.units.temperature==Fahrenheit && prefs.units.speed==Mph &&
           prefs.units.oil==KPa && prefs.units.boost==Bar && prefs.units.scale.maximum==25);
    setenv("NBT_SETTING_BOOST_MAX","30",1);
    assert(LiveOptions::load().units.scale.maximum==30);
    setenv("NBT_SETTING_BOOST_MAX","0",1);
    assert(LiveOptions::load().units.scale.maximum==15);
    int ends[2];
    assert(socketpair(AF_UNIX,SOCK_DGRAM,0,ends)==0);
    peer=ends[1];
    if(peer==10) peer=dup(peer);
    assert(dup2(ends[0],10)==10);
    assert(setenv("NBT_DIAG_FD","10",1)==0);
    Diag diag;
    assert(diag.init());
    sourceDiagnostics();
    healthDetails(diag);
    const scalar copy=*instrument(RPM);
    assert(readInstrument(diag,copy).status==Diag::kMalformed);
    // A truncated overlong response must never look like a 13-byte pump report.
    {
        const auto &r=*auxiliaryInstrument(TURBO_PUMP_ACTUAL);
        uint8_t wire[64],reply[18]={0x62,uint8_t(r.id>>8),uint8_t(r.id)};
        int n=nbt_diag_reply_encode(0x12,++sequence,0,NBT_DIAG_VIA_MOST,reply,sizeof reply,wire,sizeof wire);
        assert(n>0 && send(peer,wire,n,0)==n);
        assert(readInstrument(diag,r).issue==Issue::BadLength);
        assert(diag.last_via()==Diag::kViaMost && recv(peer,wire,sizeof wire,0)==9);
    }
    assert(!instrument(BRAKE) && !instrument(FL_P) && !instrument(CYL1));
    Schedule schedule;
    Telemetry data;
    unsigned raw[CHANNELS]={};
    raw[BOOST]=25600; raw[RPM]=6170; raw[OIL]=192; raw[PRESSURE]=3150;
    raw[COOLANT]=3651; raw[TRANS]=178; raw[INTAKE]=108; raw[AFR]=4096;
    raw[SPEED]=8100; raw[PEDAL]=2200; raw[OUTSIDE]=128;
    for(unsigned i=0;i<InstrumentCount;i++) {
        uint64_t now=1000+i*RequestGap;
        const scalar *r=schedule.next(now);
        assert(r && r->channel==instruments[i]);
        Reading reading=exchange(diag,r->channel,raw[r->channel]);
        assert(reading.valid);
        data.update(r->channel,now,now,reading);
    }
    View full=data.view(1600);
    assert(full.s.value[RPM]==3085 && full.s.value[OIL]==96);
    assert(full.peak.valid && full.peak.psi>14.31 && full.peak.psi<14.32);
    assert(full.s.value[PEDAL]==55 && full.s.value[OUTSIDE]==24);
    {
        Telemetry parked;
        TravelTest t;
        t.press(parked,100);
        assert(!t.active && !t.used);
        t.press(data,1600);
        assert(!t.active && !t.used);
        parked.update(SPEED,10,20,{Diag::kOk,0,true});
        t.observeEngine(parked,20);
        t.observeEngine(parked,80); // Seeing the same sample twice cannot arm.
        t.press(parked,90);
        assert(!t.active && !t.used);
        parked.update(SPEED,100,110,{Diag::kOk,0,true});
        t.observeEngine(parked,110);
        t.press(parked,120);
        assert(t.ready(parked,120));
        TravelTest rejected=t;
        rejected.accept(parked,120,130,{Diag::kOk,0,false,Issue::Rejected});
        assert(!rejected.active && !rejected.verified);
        t.accept(parked,120,130,{Diag::kOk,0,false});
        assert(t.verified && !t.ready(parked,1119) && t.ready(parked,1120));
        t.accept(parked,1120,1150,{Diag::kOk,0.04,true});
        assert(t.samples==1 && t.low==0.04 && !t.ready(parked,2000));
        TravelTest expired=t;
        assert(!expired.ready(parked,2120) && !expired.active);
        parked.update(SPEED,2050,2070,{Diag::kOk,0,true});
        t.observeEngine(parked,2070);
        t.accept(parked,2120,2150,{Diag::kOk,12.25,true});
        assert(t.high==12.25 && t.samples==2);
        Feeds contact;
        contact.observe(2150,1,feedNames[4],R"({"brakeContact":19})");
        capture("live-travel.bgra",parked.view(2150),TravelPage,Settings(),Session(),contact,LiveTrace(),t);
        TravelTest denied=t;
        Reading refusal{Diag::kOk,0,false,Issue::Rejected};
        refusal.negativeCode=0x31;
        denied.accept(parked,3120,3160,refusal);
        assert(!denied.active && !strcmp(denied.reason,"Travel rejected (NRC 0x31)"));
        capture("live-travel-error.bgra",parked.view(3160),TravelPage,Settings(),Session(),contact,LiveTrace(),denied);
        TravelTest cancelled=t;
        cancelled.press(parked,2200);
        cancelled.accept(parked,3120,3160,{Diag::kOk,16,true});
        cancelled.press(parked,3200);
        assert(!cancelled.active && cancelled.samples==2);
        TravelTest timeout=t;
        parked.update(SPEED,30100,30110,{Diag::kOk,0,true});
        assert(!timeout.ready(parked,30120) && !timeout.active);
        parked.update(SPEED,30200,30210,{Diag::kOk,1,true});
        TravelTest moving;
        moving.press(parked,30210);
        assert(!moving.active);
    }
    {
        Telemetry parked;
        TravelTest t;
        Feeds feeds;
        auto speed=[&](uint64_t sent,double value) {
            parked.update(SPEED,sent,sent+10,{Diag::kOk,value,true});
            t.observeEngine(parked,sent+10);
        };
        speed(500,0);
        speed(1000,0);
        assert(t.stationary(parked,1100));
        feeds.observe(1100,2,feedNames[2],R"({"speedActual":18})");
        t.observeSpeed(feeds,1100);
        t.press(parked,1100);
        assert(!t.active && !t.used);
        speed(1200,0);
        speed(1600,0);
        feeds.observe(1650,3,feedNames[2],R"({"speedActual":65535})");
        t.observeSpeed(feeds,1650);
        assert(t.cdsMoving);
        t.observeSpeed(feeds,2350);
        assert(!t.stationary(parked,2350));
        t.observeSpeed(feeds,2351);
        t.observeEngine(parked,2351); // The 1600 reply predates the last veto.
        assert(!t.stationary(parked,2351));
        speed(2400,0);
        assert(!t.stationary(parked,2410));
        speed(2800,0);
        assert(t.stationary(parked,2810));
        feeds.observe(2850,4,feedNames[2],R"({"speedActual":0})");
        t.observeSpeed(feeds,2850);
        speed(2900,0.01); // Positive, even when it would round to zero.
        assert(!t.stationary(parked,2910));
        speed(3000,0);
        speed(5200,0); // A gap longer than the speed lifetime restarts proof.
        assert(!t.stationary(parked,5210));
        speed(5500,0);
        t.press(parked,5520);
        assert(t.active);
        feeds.observe(5530,5,feedNames[2],R"({"speedActual":1})");
        t.observeSpeed(feeds,5530);
        t.accept(parked,5520,5550,{Diag::kOk,0,false});
        assert(!t.active && !t.verified && !t.samples);
    }
    capture("live.bgra",full);
    Feeds feeds;
    LiveTrace trace;
    snapshot sample=full.s;
    Drive drive;
    drive.reset(0);
    for(int i=0;i<=160;++i) {
        sample.time=50*i;
        sample.value[PEDAL]=55+36*std::sin(.1*(i-160));
        sample.value[BOOST]=5+(full.s.value[BOOST]-5)*std::cos(.1*(i-160));
        trace.observe(sample,i%60<10);
        char event[128];
        snprintf(event,sizeof event,R"({"acceleration":{"lateral":%.2f,"longitudinal":%.2f}})",
                 5*std::sin(i*.06),4*std::cos(i*.11));
        feeds.observe(sample.time,i+1,feedNames[3],event);
        drive.observe(sample,feeds.trail);
    }
    View driving=full;
    driving.s.time=8000;
    feeds.observe(8000,1,feedNames[0],R"({"acceleratorPedal":{"position":55}})");
    feeds.observe(8000,1,feedNames[1],R"({"RPMSpeed":3085})");
    feeds.observe(8000,1,feedNames[2],R"({"speedActual":108})");
    feeds.observe(8000,1,feedNames[4],R"({"brakeContact":0})");
    feeds.apply(driving.s,driving.info.at);
    for(int n=0;n<=60;n++) {
        char event[64];
        snprintf(event,sizeof event,R"({"clutchPedal":{"position":%d}})",n<=50?2*n:100-4*(n-50));
        feeds.observe(5000+50*n,n+1,feedNames[5],event);
    }
    feeds.observe(5000,1,feedNames[6],R"({"gear":1})");
    feeds.observe(6000,2,feedNames[6],R"({"gear":4})");
    feeds.observe(7000,3,feedNames[6],R"({"gear":1})");
    feeds.observe(7900,4,feedNames[6],R"({"gear":5})");
    Feeds switches;
    switches.observe(7000,1,feedNames[5],R"({"clutchPedal":{"position":0}})");
    switches.observe(7950,2,feedNames[5],R"({"clutchPedal":{"position":1}})");
    for(unsigned n=1;n<=12;n++) switches.observe(6800+100*n,n,feedNames[6],R"({"gear":0})");
    assert(switches.levels==2 && !switches.gearChanges && !switches.gearLabel());
    capture("live-manual.bgra",driving,ManualPage,Settings(),Session(),switches);
    assert(drawLive(pixels,driving,ManualPage,Settings(),Session(),feeds));
    Tyres tyres;
    const uint8_t units[]={0,0,0,1,0,0,0,3,0,0,0,0};
    const uint8_t status[]={0,0,0x20,0,0};
    const uint8_t pressure[]={1,86,1,84,1,94,1,92};
    const uint8_t temp[]={0,72,0,74,0,81,0,84};
    Tyres blocked;
    blocked.route="Gateway unavailable";
    blocked.requested=blocked.failed=2;
    blocked.apply(driving.s);
    capture("live-tyres-gateway.bgra",driving,TyresPage,Settings(),Session(),feeds,trace,TravelTest(),blocked);
    Tyres configured;
    configured.route="Gateway sent";
    configured.requested=configured.handedOff=16;
    configured.observeCdsUnits(100,3,1);
    configured.observe(7460,Tyres::Status,status,sizeof status);
    configured.observe(7850,Tyres::Pressure,pressure,sizeof pressure);
    configured.observe(7910,Tyres::Temperature,temp,sizeof temp);
    configured.apply(driving.s);
    assert((driving.s.valid&WHEEL_BITS)==WHEEL_BITS);
    capture("live-tyres-cds.bgra",driving,TyresPage,Settings(),Session(),feeds,trace,TravelTest(),configured);
    View held=driving;
    held.s.time+=12000;
    configured.apply(held.s);
    assert((held.s.valid&WHEEL_BITS)==WHEEL_BITS);
    capture("live-tyres-held.bgra",held,TyresPage,Settings(),Session(),feeds,trace,TravelTest(),configured);
    tyres.route="Sent";
    tyres.requested=tyres.handedOff=32;
    tyres.observe(7300,Tyres::Units,units,sizeof units);
    tyres.observe(7460,Tyres::Status,status,sizeof status);
    tyres.observe(7850,Tyres::Pressure,pressure,sizeof pressure);
    tyres.observe(7910,Tyres::Temperature,temp,sizeof temp);
    tyres.apply(driving.s);
    assert((driving.s.valid&WHEEL_BITS)==WHEEL_BITS);
    trace.observe(driving.s,feeds.brake(8000));
    capture("live-tyres.bgra",driving,TyresPage,Settings(),Session(),feeds,trace,TravelTest(),tyres);
    capture("live-daily.bgra",driving,DailyPage,Settings(),Session(),feeds,trace,TravelTest(),tyres);
    capture("live-daily-tiles.bgra",driving,DailyPage,Settings(),Session(),feeds,trace,TravelTest(),tyres);
    capture("live-sport.bgra",driving,SportPage,Settings(),Session(),feeds,trace,TravelTest(),tyres);
    capture("live-sport-tiles.bgra",driving,SportPage,Settings(),Session(),feeds,trace,TravelTest(),tyres);
    capture("live-actions.bgra",driving,DailyPage,Settings(),Session(),feeds,trace,TravelTest(),tyres);
    View pit=driving;
    put(&pit.s,SPEED,0);
    capture("live-pit.bgra",pit,TrackPage,Settings(),Session(),feeds,trace,TravelTest(),tyres);
    capture("live-pit-tiles.bgra",pit,TrackPage,Settings(),Session(),feeds,trace,TravelTest(),tyres);
    capture("live-track.bgra",driving,TrackPage,Settings(),Session(),feeds,trace,TravelTest(),tyres);
    capture("live-track-tiles.bgra",driving,TrackPage,Settings(),Session(),feeds,trace,TravelTest(),tyres);
    capture("live-overview-tyres.bgra",driving,OverviewPage,Settings(),Session(),feeds,trace,TravelTest(),tyres,true);
    assert(drawLive(pixels,driving,TyresPage,prefs.units,Session(),feeds,trace,TravelTest(),tyres));
    put(&driving.s,RADIATOR,76);
    put(&driving.s,RADIATOR_FAN_REQUEST,38);
    put(&driving.s,TURBO_PUMP_ACTUAL,46);
    put(&driving.s,TURBO_PUMP_TARGET,48);
    put(&driving.s,TURBO_PUMP_CURRENT,2.4);
    put(&driving.s,MANIFOLD,12.7);
    put(&driving.s,PRE_THROTTLE,44);
    put(&driving.s,RAIL_ACTUAL,2942);
    put(&driving.s,RAIL_TARGET,2970);
    put(&driving.s,FUEL_TEMP,35);
    View rejected=driving;
    rejected.s.valid&=~(BIT(TURBO_PUMP_ACTUAL)|BIT(TURBO_PUMP_CURRENT)|BIT(RADIATOR));
    for(auto ch:{TURBO_PUMP_ACTUAL,TURBO_PUMP_CURRENT}) {
        rejected.info.issue[ch]=Issue::Rejected;
        rejected.info.nrc[ch]=0x31;
    }
    rejected.info.issue[RADIATOR]=Issue::Timeout;
    capture("live-cooling-error.bgra",rejected,CoolingPage);
    const char *paths[]={"live-sprint","live-grip","live-apex","live-orbit","live-shift","live-trace","live-vector","live-cooling","live-fuel","live-drive"};
    for(int page=SprintPage;page<FeedsPage;page++) {
        char file[64];
        snprintf(file,sizeof file,"%s.bgra",paths[page-1]);
        capture(file,driving,LivePage(page),Settings(),Session(),feeds,trace,TravelTest(),tyres,false,drive);
        assert(drawLive(pixels,driving,LivePage(page),prefs.units,Session(),feeds,trace,TravelTest(),tyres,false,drive));
    }
    {
        // Sources takes a raw engine view, before the dashboard overlay.
        Telemetry engine;
        engine.update(SPEED,7840,7850,{Diag::kOk,106/1.609344,true});
        engine.update(PEDAL,8190,8210,{Diag::kOk,51,true});
        engine.update(RPM,8230,8250,{Diag::kOk,3130,true});
        Feeds events=feeds;
        events.observe(8290,2,feedNames[1],R"({"RPMSpeed":3140})");
        events.observe(8300,162,feedNames[3],R"({"acceleration":{"lateral":-0.9,"longitudinal":1.3}})");
        capture("live-feeds.bgra",engine.view(8320),FeedsPage,Settings(),Session(),events);
    }
    View gap=driving;
    gap.s.time+=251;
    capture("live-vector-held.bgra",gap,VectorPage,Settings(),Session(),feeds,trace,TravelTest(),tyres,false,drive);
    Feeds high=feeds;
    Drive peaks=drive;
    View corner=driving;
    corner.s.time+=50;
    high.observe(corner.s.time,162,feedNames[3],R"({"acceleration":{"lateral":-11.4,"longitudinal":-3.1}})");
    peaks.observe(corner.s,high.trail);
    assert(high.trail.range(corner.s.time,peaks.combined.value)==1.5);
    capture("live-vector-high.bgra",corner,VectorPage,Settings(),Session(),high,trace,TravelTest(),tyres,false,peaks);
    View vacuum=full;
    Reading low=exchange(diag,BOOST,6400);
    assert(low.valid && low.value < -7.43 && low.value > -7.45);
    put(&vacuum.s,BOOST,low.value);
    capture("live-vacuum.bgra",vacuum);
    sample.time=8200;
    sample.valid=BIT(PEDAL);
    trace.observe(sample);
    assert(trace.mask[InputTrace::Steps]==BIT(PEDAL) && !trace.mask[InputTrace::Steps-1]);
    sample.time=20000;
    trace.observe(sample);
    for(int i=0;i<InputTrace::Steps;++i) assert(!trace.mask[i]);
    capture("live-units.bgra",full,OverviewPage,prefs.units);
    Settings metric;
    metric.boost=Bar;
    capture("live-bar.bgra",full,OverviewPage,metric);
    metric.boost=KPa;
    capture("live-kpa.bgra",full,OverviewPage,metric);
    for(auto top:{15,20,25,30,40}) for(auto boost:{Psi,Bar,KPa}) for(auto oil:{Psi,Bar,KPa}) {
        Settings opts=prefs.units;
        opts.boost=boost;
        opts.oil=oil;
        assert(opts.scale.set(top,0));
        assert(drawLive(pixels,full,OverviewPage,opts) && drawLive(pixels,full,SprintPage,opts));
    }
    Session stats;
    Schedule sessionSchedule;
    Telemetry sessionData;
    for(unsigned sent=0;sent<30000;) {
        const scalar *r=sessionSchedule.next(sent);
        if(!r) { sent+=RequestGap; continue; }
        unsigned ch=r->channel;
        unsigned received=sent+17+(sent+ch)%19;
        bool valid=ch!=AFR || sent>=24000;
        Reading result{Diag::kOk,full.s.value[ch],valid,valid?Issue::None:Issue::OutOfRange};
        sessionSchedule.complete(ch,sent,received,result);
        stats.update(ch,sent,received,result);
        sessionData.update(ch,sent,received,result,Diag::kViaMost);
        sent=received+RequestGap;
    }
    View timed=sessionData.view(30050);
    HealthView h;
    h.state="Saved locally";
    h.hz[0]=8.18; h.hz[1]=8.12; h.hz[2]=4.25; h.hz[3]=1.83;
    h.core=10; h.detail=8; h.feeds=6; h.wheels=0;
    h.untested=1; h.unavailable=1; h.unsupported=1;
    h.attempts=594; h.valid=558; h.meanMs=42; h.maxMs=501;
    h.timeouts=3; h.rejected=2; h.busy=0; h.groups=54; h.misses=1; h.seconds=45;
    capture("live-health.bgra",timed,HealthPage,Settings(),stats,feeds,trace,TravelTest(),tyres,false,drive,h);
    stats.groups=54;
    capture("live-session.bgra",timed,SessionPage,Settings(),stats);
    {
        Telemetry test=data;
        auto bad=exchange(diag,AFR,65535);
        assert(!bad.valid && bad.issue==Issue::OutOfRange);
        test.update(AFR,1600,1625,bad,Diag::kViaMost);
        View ten=test.view(1625);
        assert(ten.fresh==10 && !(ten.s.valid&BIT(AFR)));
        assert(ten.info.issue[AFR]==Issue::OutOfRange);
        capture("live-afr.bgra",ten,SignalsPage);
        test.update(AFR,1850,1875,exchange(diag,AFR,4096),Diag::kViaMost);
        View back=test.view(1875);
        assert(back.fresh==11 && back.info.issue[AFR]==Issue::None);
        assert(back.s.value[AFR]>14.69 && back.s.value[AFR]<14.71);
        test.update(AFR,2200,4200,{Diag::kTimeout});
        test.update(OIL,4250,4260,{Diag::kOk,96,true});
        assert(test.view(4260).info.issue[AFR]==Issue::Timeout);
        assert(!(test.view(4260).info.sampled&BIT(AFR)));
        test.update(AFR,4500,4510,exchange(diag,AFR,0,0,0,false,true));
        assert(test.view(4510).info.issue[AFR]==Issue::Rejected);
        test.update(AFR,4800,4810,exchange(diag,AFR,4096));
        assert(test.view(5801).info.issue[AFR]==Issue::None);
        assert(!(test.view(5801).s.valid&BIT(AFR)));
    }
    assert(!exchange(diag,RPM,112,4).valid && !exchange(diag,RPM,112,6).valid);
    assert(!exchange(diag,BOOST,25600,0,0,true).valid);
    assert(exchange(diag,BOOST,25600,0,0,false,true).negativeCode==0x31);
    assert(!exchange(diag,RPM,65535).valid && !exchange(diag,TRANS,255).valid);
    assert(!exchange(diag,PEDAL,4001).valid);
    assert(!data.view(999).s.valid);
    Reading invalid=exchange(diag,RPM,65535);
    data.update(RPM,1700,1775,invalid,diag.last_via());
    assert(!(data.view(1775).s.valid&BIT(RPM)));
    View partial=data.view(2600);
    assert(!partial.peak.valid && !(partial.s.valid&BIT(BOOST)) && partial.s.valid&BIT(OIL));
    assert(drawLive(pixels,partial,SprintPage));
    capture("live-partial.bgra",partial);
    capture("live-signals.bgra",partial,SignalsPage);
    assert(!data.view(7000).s.valid);
    capture("live-waiting.bgra",Telemetry().view(1000));
    capture("live-reconnecting.bgra",data.view(7000),SignalsPage);
    data.update(BOOST,7000,9000,exchange(diag,BOOST,30000));
    assert(!data.view(9000).peak.valid);
    data.update(BOOST,30500,30501,exchange(diag,BOOST,12800));
    assert(data.view(30999).peak.psi==full.peak.psi && data.view(31000).peak.psi<0);
    data.update(RPM,31000,31000,exchange(diag,RPM,0,0,NBT_DIAG_BUSY));
    assert(data.view(31000).fresh==1 && !data.view(31501).s.valid);
    // Match replay/example.csv at the busy response. Fast channels expire
    // while slower measurements retain their original timestamps.
    Telemetry contended;
    for(unsigned i=0;i<InstrumentCount;++i) {
        unsigned ch=instruments[i];
        contended.update(ch,75*i,75*i+25,{Diag::kOk,full.s.value[ch],true});
    }
    contended.update(BOOST,825,875,{Diag::kOk,7.1,true});
    contended.update(RPM,925,1000,{Diag::kOk,0,false});
    contended.update(BOOST,2200,2500,{Diag::kBusy});
    assert(contended.view(2500).fresh==6);
    capture("live-busy.bgra",contended.view(2500));
    // A pending request must not block Back or a Manager stop.
    {
        Live app;
        app.start();
        uint8_t wire[16];
        assert(recv(peer,wire,sizeof wire,0)==9);
        assert(app.draw(pixels));
    }
    puts("Passed offline DME bridge and live renderer tests");
}

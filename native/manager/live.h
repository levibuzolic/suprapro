#pragma once
#include "live_options.h"
#include "health.h"
#include "live_sprint.h"
#include "session.h"
#include "live_feeds.h"
#include "travel.h"
#include "live_tyres.h"
#include "manual.h"
#include "live_lab.h"
#include "drive.h"
#include "live_powertrain.h"
#include "telemetry.h"
#include "nbt/app/clock.hpp"
#include <unistd.h>
#ifdef SUPRAPRO_MOST
#include "most_reader.h"
#include "nbt/app/car_data.hpp"
#include "vehicle_units.h"

#include "../telemetry/diagnostic_lease.h"
#endif

namespace suprapro {
inline void liveFooter(Canvas &out,const View &v,LivePage page,const TravelTest &test,bool advanced) {
    out.box(0,426,Width,54,surface);
    out.box(0,426,Width,1,divider);
    const bool diagnostic=page>=FeedsPage;
    const int first=diagnostic?FeedsPage:0;
    const int count=diagnostic?(advanced?LivePages:ManualPage)-FeedsPage:int(FeedsPage);
    const int w=diagnostic?(advanced?126:150):LiveTabWidth, left=(Width-count*w)/2;
    out.box(left+w*(page-first),427,w,53,selectedTab);
    out.box(left+w*(page-first),426,w,3,red);
    for(int i=0;i<count;i++)
        out.text(liveNames[i+first],left+w*i+w/2,453,diagnostic?18:16,i+first==page?ink:muted,Centre);
    out.text(v.status,24,453,18,v.fresh?muted:amber);
    out.text(page==TravelPage?(test.active?"PRESS TO STOP":test.used?"TURN FOR DATA":"PRESS TO TEST"):
             page==SessionPage?"PRESS TO RESET":diagnostic?"PRESS FOR DASH":"PRESS FOR DATA",1256,453,16,muted,Right);
}

inline const char *issueName(Issue issue) {
    switch(issue) {
    case Issue::OutOfRange: return "Out of range";
    case Issue::BadLength: return "Bad length";
    case Issue::Rejected: return "Rejected";
    case Issue::Timeout: return "Timeout";
    case Issue::NoMatch: return "No match";
    default: return "Invalid";
    }
}

struct SignalRow { unsigned channel; const char *name; };
const SignalRow rows[]={{BOOST,"Boost"},{RPM,"Engine speed"},{PEDAL,"Accelerator"},
        {AFR,"Air–fuel ratio"},{SPEED,"Speed"},{PRESSURE,"Oil pressure"},
        {OIL,"Engine oil"},{COOLANT,"Coolant"},{TRANS,"Gearbox"},{INTAKE,"Intake air"},{OUTSIDE,"Outside"}};
static_assert(sizeof rows/sizeof rows[0]==InstrumentCount,"Missing signal row");

inline void drawSession(Canvas &out,const View &v,const Session &stats) {
    char buf[64];
    unsigned elapsed=stats.started && v.s.time>=stats.start?unsigned((v.s.time-stats.start)/1000):0;
    out.text("Session",24,33,26,ink);
    snprintf(buf,sizeof buf,"%02u:%02u",elapsed/60,elapsed%60);
    out.text(buf,165,34,22,muted,Left,true);
    snprintf(buf,sizeof buf,"%s    %u groups    %u missed",
             stats.singles?"Single":stats.fallback?"Fallback":"Auto",stats.groups,stats.groupMisses);
    out.text(buf,300,34,18,muted);
    out.text("Gap between valid samples    /    Max request time",1256,34,19,muted,Right);
    for(int col=0;col<2;col++) {
        int x=22+624*col;
        out.box(x,65,612,344,surface,PanelRadius);
        out.text(col?"TEMPERATURES":"DRIVING",x+22,88,15,muted);
        out.text("VALID",x+254,88,15,muted,Right);
        out.text("MISSED",x+355,88,15,muted,Right);
        out.text("GAP (ms)",x+469,88,15,muted,Right);
        out.text("MAX (ms)",x+590,88,15,muted,Right);
        out.box(x+22,110,568,1,divider);
    }
    unsigned total=0,valid=0;
    for(unsigned i=0;i<InstrumentCount;i++) {
        const auto &r=stats.row[rows[i].channel];
        total+=r.attempts;
        valid+=r.valid;
        int x=i<6?22:646,y=135+49*(i%6);
        out.text(rows[i].name,x+22,y,20,ink);
        if(r.attempts) snprintf(buf,sizeof buf,"%u%%",unsigned(100ULL*r.valid/r.attempts));
        out.text(r.attempts?buf:"–",x+254,y,20,!r.attempts?muted:r.errors?amber:green,Right,true);
        auto metric=[&](unsigned n,int dx,bool available) {
            snprintf(buf,sizeof buf,n>99999?"99999+":"%u",n);
            out.text(available?buf:"–",x+dx,y,20,available?ink:muted,Right,true);
        };
        metric(r.errors,355,r.attempts);
        metric(r.intervalMs,469,r.valid>=2);
        metric(r.slowestMs,590,r.attempts);
    }
    out.box(668,356,568,1,divider);
    snprintf(buf,sizeof buf,"%u / %u usable    /    AFR out of range   %u",valid,total,stats.afrOutOfRange);
    out.text(buf,668,382,17,muted);
}

inline void drawSignals(Canvas &out,const View &v) {
    char buf[48];
    out.text("Engine signals",24,33,26,ink);
    snprintf(buf,sizeof buf,"%u / %u fresh",v.fresh,unsigned(InstrumentCount));
    out.text(buf,260,34,20,v.fresh==InstrumentCount?green:amber);
    const Diagnostics &info=v.info;
    if(info.route!=Diag::kViaNone) {
        snprintf(buf,sizeof buf,"Last request    %s    %u ms",info.route==Diag::kViaMost?"MOST":"Gateway",info.latency);
        out.text(buf,1256,34,19,muted,Right);
    }
    for(int col=0;col<2;col++) {
        int x=22+624*col;
        out.box(x,65,612,344,surface,PanelRadius);
        out.text(col?"TEMPERATURES":"DRIVING",x+22,88,15,muted);
        out.text("AGE (ms)",x+313,88,15,muted,Right);
        out.text("LIMIT (ms)",x+438,88,15,muted,Right);
        out.text("STATE",x+590,88,15,muted,Right);
        out.box(x+22,110,568,1,divider);
    }
    for(unsigned i=0;i<InstrumentCount;i++) {
        unsigned ch=rows[i].channel;
        int x=i<6?22:646,y=135+49*(i%6);
        bool fresh=v.s.valid&BIT(ch),invalid=info.invalid&BIT(ch);
        bool sampled=(info.sampled&BIT(ch)) && info.at[ch]<=v.s.time;
        out.text(rows[i].name,x+22,y,20,ink);
        if(sampled) {
            uint64_t age=v.s.time-info.at[ch];
            snprintf(buf,sizeof buf,age>99999?"99999+":"%u",unsigned(age));
        } else snprintf(buf,sizeof buf,"–");
        out.text(buf,x+313,y,22,fresh?ink:muted,Right,true);
        snprintf(buf,sizeof buf,"%u",lifetime(ch));
        out.text(buf,x+438,y,20,muted,Right,true);
        out.text(fresh?"Fresh":invalid?issueName(info.issue[ch]):sampled?"Expired":"–",x+590,y,19,
                 fresh?green:invalid||sampled?amber:muted,Right);
    }
    out.box(668,356,568,1,divider);
    out.text("Age starts when the request is sent.",668,382,17,muted);
}

inline bool drawLive(uint32_t *pixels,const View &view,LivePage page=OverviewPage,
                     const Settings &opts=Settings(),const Session &stats=Session(),
                     const Feeds &feeds=Feeds(),const LiveTrace &trace=LiveTrace(),
                     const TravelTest &test=TravelTest(),const Tyres &tyres=Tyres(),
                     bool overviewTyres=false,const Drive &drive=Drive(),bool advanced=false,
                     const HealthView &healthView=HealthView()) {
    Canvas out(pixels);
    const snapshot &s=view.s;
    const Trail &trail=feeds.trail;
    Frame<Canvas> frame={out,s,opts,trail,false,false,view.peak,{}};
    out.box(0,0,Width,Height,bg);
    liveFooter(out,view,page,test,advanced || page>=ManualPage);
    if(page!=OverviewPage) {
        if(page==SprintPage) drawSprint(out,view,opts,trail);
        if(page==GripPage) {
            frame.unavailable=!(s.valid&BIT(RPM));
            frame.header();
            frame.unavailable=false;
            frame.forces(213);
            frame.motion(true);
            frame.panel(836,48,422,232);
            frame.unavailable=!(s.valid&BIT(SPEED));
            out.text(frame.num(opts.velocity(s.value[SPEED])),1047,148,118,ink,Centre,true);
            out.text(opts.speedUnit(),1047,239,24,muted,Centre);
            frame.unavailable=false;
            frame.pedals(feeds.brake(s.time),s.valid);
        }
        if(page>=ApexPage && page<VectorPage) {
            drawLab(out,view,opts,trail,trace,LabPage(page-ApexPage),feeds.brake(s.time));
        }
        if(page==VectorPage) {
            drawDirection(out,drive);
            drawEnvelope(out,drive,trail.range(s.time,drive.combined.value));
            LabFrame<Canvas>(frame,trace.mask).vector(drive.combined.value);
        }
        if(page==DrivePage) drawDrive(out,drive,s.time,opts);
        if(page==CoolingPage) drawCooling(out,view,opts);
        if(page==FuelPage) drawFuel(out,view,opts);
        if(page==HealthPage) drawHealth(out,healthView);
        if(page==TyresPage) drawTyres(out,s,opts,tyres);
        if(page==TravelPage) drawTravel(out,test,feeds,s.time);
        if(page==ManualPage) drawManual(out,feeds,s.time);
        if(page==FeedsPage) drawFeeds(out,feeds,s.time);
        if(page==SignalsPage) drawSignals(out,view);
        if(page==SessionPage) drawSession(out,view,stats);
        return !out.missingGlyph;
    }
    frame.unavailable=!(s.valid&BIT(RPM));
    frame.header();
    frame.unavailable=!(s.valid&BIT(BOOST));
    frame.dial();
    frame.unavailable=false;
    frame.engine(s.valid);
    if(overviewTyres) frame.tyres(s.valid);
    else {
        frame.panel(836,48,422,232);
        frame.unavailable=!(s.valid&BIT(SPEED));
        out.text(frame.num(opts.velocity(s.value[SPEED])),1047,148,118,ink,Centre,true);
        out.text(opts.speedUnit(),1047,239,24,muted,Centre);
    }
    frame.panel(836,294,422,116);
    frame.unavailable=!(s.valid&BIT(PEDAL));
    out.text("Accel",860,328,20,muted);
    out.bar(944,323,198,BarHeight,BarRadius,int(s.value[PEDAL]*1.98+.5),track,ink);
    out.text(frame.num(s.value[PEDAL]),1204,328,28,ink,Right,true);
    out.text("%",1212,328,16,muted);
    frame.unavailable=!(s.valid&BIT(OUTSIDE));
    out.text("Outside",860,375,20,muted);
    out.text(frame.num(opts.degrees(s.value[OUTSIDE])),1204,375,28,ink,Right,true);
    out.text(opts.degreeUnit(),1212,375,16,muted);
    return !out.missingGlyph;
}

class Live {
#ifdef SUPRAPRO_MOST
    MostReader diag;
    Diag manager;
    nbt::app::CarData cds;

    bool haveCds=false,haveVehicle=false;
    VehicleUnits vehicleUnits;
    MostReader::Snapshot network{};
#else
    Diag diag;
#endif
    Telemetry data;
    pthread_t thread;
    pthread_mutex_t mutex;
    bool running=false,stop=false;
    Session session;
    TravelTest travel;
    const LiveOptions options=LiveOptions::load();
    Navigation nav{options.first,options.advanced};
    Drive drive;
    Auxiliary aux;
    Feeds feeds;
    LiveTrace trace;
    Health audit;
    const char *fileState="Off";
#ifdef SUPRAPRO_MOST
    ReportFile report;
    void useManager() {
        session.singles=!options.gatewayTrial;
        travel.stop();
        travel.used=true;
        travel.status="Requires direct MOST";
        travel.reason[0]=0;
    }
    // Only the polling thread writes during a launch. Take a short snapshot
    // under the display lock, then release it and the lease before file I/O.
    void checkpoint(bool ended) {
        if(!report.latest[0]) return;
        if(!ended && nbt::app::monotonic_ms()<report.due) return;
        pthread_mutex_lock(&mutex);
        const uint64_t now=nbt::app::monotonic_ms();
        Health copy=audit;
        copy.background=aux.stats;
        const auto transport=network;
        pthread_mutex_unlock(&mutex);
        bool ok=report.save(copy,transport.tyres,transport,now,ended);
        pthread_mutex_lock(&mutex);
        fileState=ok?"Saved locally":"Write failed";
        pthread_mutex_unlock(&mutex);
    }
#endif

    static void *worker(void *context) {
        static_cast<Live *>(context)->poll();
        return nullptr;
    }
    void poll() {
        Schedule schedule;
#ifdef SUPRAPRO_MOST
        bool allowDetail=false;
        GatewayTrial trial;
        pthread_mutex_lock(&mutex);
        audit.worker=true;
        pthread_mutex_unlock(&mutex);
#endif
        for(;;) {
            uint64_t sent=nbt::app::monotonic_ms();
            unsigned pause=RequestGap;
            uint64_t visible=0;
            bool testing=false,fast=false,waiting=false;
            const scalar *extra=nullptr;
#ifdef SUPRAPRO_MOST
            pthread_mutex_lock(&mutex);
            const bool managed=audit.manager.active();
            visible=visibleInstruments(nav.page,options.overviewTyres);
            waiting=managed && schedule.waiting(sent);
            fast=managed && !waiting && audit.manager.fast();
            testing=!stop && !managed && travel.ready(data,sent);
            if(!stop && !waiting && !testing && allowDetail && (nav.page==CoolingPage || nav.page==FuelPage)
               && data.view(sent).fresh)
                extra=aux.next(sent,nav.page==CoolingPage,nav.page==FuelPage);
            MostReader::Batch batch;
            pthread_mutex_unlock(&mutex);
            if(!managed && haveCds) vehicleUnits.poll(cds,diag.tyres,sent);
#endif
            const scalar *r=(testing || waiting)?nullptr:extra?extra:schedule.next(sent,fast,visible);
            if(fast && !r) pause=schedule.idlePause(sent);
#ifdef SUPRAPRO_MOST
            const uint64_t deadline=sent+pause;
            bool probe=false;
            if(fast && !r) {
                pthread_mutex_lock(&mutex);
                sent=nbt::app::monotonic_ms();
                // Recheck page and remaining time after CDS processing.
                // The original wake-up remains the target even on a quick reply.
                if(!stop && sent<deadline) {
                    extra=aux.background(sent,schedule,nav.page==CoolingPage,nav.page==FuelPage);
                    r=extra;
                    probe=extra!=nullptr;
                }
                pause=sent<deadline?unsigned(deadline-sent):0;
                pthread_mutex_unlock(&mutex);
            }
#endif
            if(testing || r) {
#ifdef SUPRAPRO_MOST
                Reading reading;
                auto route=Diag::kViaNone;
                uint64_t managerStart=0;
                if(managed) {
                    // Manager reserves the shared loopback lease. Wrapping the
                    // SDK request in reserve_gateway() would block our own host.
                    managerStart=nbt::app::monotonic_ms();
                    if(options.gatewayTrial && !extra && trial.eligible(r->channel,fast))
                        reading=GatewayTrial::request(manager,batch);
                    else reading=probe?readInstrument(manager,*r,BackgroundTimeout):readInstrument(manager,*r);
                    route=manager.last_via();
                } else {
                    int lease=reserve_gateway();
                    if(lease<0) reading={errno==EADDRINUSE?Diag::kBusy:Diag::kNoChannel};
                    else {
                        route=Diag::kViaMost;
                        if(testing) reading=diag.readBrake();
                        else if(extra || !options.grouped) reading=diag.read(*r);
                        else reading=diag.readBatch(*r,batch);
                        close(lease);
                    }
                }
#else
                Reading reading=readInstrument(diag,*r);
                auto route=diag.last_via();
#endif
                uint64_t received=nbt::app::monotonic_ms();
                if(reading.status==Diag::kOk) pause=replyPause(sent,received);
                pthread_mutex_lock(&mutex);
#ifdef SUPRAPRO_MOST
                if(!managed) network=diag.snapshot();
                if(managed) {
                    pause=audit.manager.record(reading,route,r->channel,managerStart,received);
                    if(options.gatewayTrial) {
                        trial.observe(r->channel,route,reading.valid,batch.grouped,received-managerStart);
                        batch.fallback=trial.fallback();
                    }
                }
                if(probe) pause=backgroundPause(pause,received,deadline);
                if(!managed && route==Diag::kViaNone) {
                    if(reading.status==Diag::kBusy) ++audit.busy;
                    else ++audit.leaseErrors;
                } else if(!testing && reading.status!=Diag::kCancelled) {
                    if(!managed && (reading.status==Diag::kNoChannel || (!extra && !batch.grouped)) &&
                       audit.manager.coreResult(reading.status)) {
                        useManager();
                        schedule.channelFailures=0;
                    }
                    if(batch.grouped) {
                        if(reading.valid && batch.fallback) ++audit.groupSlow;
                        if(reading.valid && audit.fallback && !batch.fallback) ++audit.groupRecovered;
                        if(managed && route==Diag::kViaMost) ++audit.groupRerouted;
                        audit.fallback=batch.fallback;
                        if(!reading.valid) ++audit.misses;
                        else {
                            ++audit.groups;
                            audit.sample(BOOST,sent,received,reading);
                            audit.sample(RPM,sent,received,batch.rpm);
                            audit.sample(PRESSURE,sent,received,batch.pressure);
                        }
                    } else audit.sample(r->channel,sent,received,reading);
                }
                if(!probe) allowDetail=!testing && !extra && reading.valid;
                if(extra) {
                    aux.complete(r->channel,sent,received,reading,probe);
                } else if(batch.grouped) {
                    session.fallback=batch.fallback;
                    if(managed) schedule.managerResult(BOOST,received,reading);
                    if(reading.valid) {
                        ++session.groups;
                        schedule.complete(BOOST,sent,received,reading);
                        for(unsigned ch:{BOOST,RPM,PRESSURE}) {
                            const Reading &sample=ch==BOOST?reading:ch==RPM?batch.rpm:batch.pressure;
                            schedule.seen|=BIT(ch);
                            schedule.last[ch]=sent;
                            schedule.due[ch]=sent+instrument(ch)->interval;
                            session.update(ch,sent,received,sample);
                            data.update(ch,sent,received,sample,route);
                        }
                    } else {
                        ++session.groupMisses;
                        // No data from a failed group. The next boost turn is a single.
                        // Respect transport backoff, but a rejected group does
                        // not imply an unsupported individual boost identifier.
                        if(reading.status!=Diag::kOk) schedule.complete(BOOST,sent,received,reading);
                        if(reading.status==Diag::kOk || reading.status==Diag::kTimeout)
                            schedule.due[BOOST]=sent+instrument(BOOST)->interval;
                    }
                } else
#endif
                if(testing) travel.accept(data,sent,received,reading);
                else {
                    schedule.complete(r->channel,sent,received,reading);
#ifdef SUPRAPRO_MOST
                    if(managed) schedule.managerResult(r->channel,received,reading);
#endif
                    session.update(r->channel,sent,received,reading);
                    data.update(r->channel,sent,received,reading,route);
                }
                travel.observeEngine(data,received);
                pthread_mutex_unlock(&mutex);
                if(testing || extra) {
                    if(reading.status==Diag::kCancelled) break;
                } else if(!schedule.retry(reading.status)) break;
            }
#ifdef SUPRAPRO_MOST
            checkpoint(false);
#endif
            usleep(pause*1000);
            pthread_mutex_lock(&mutex);
            bool done=stop;
            pthread_mutex_unlock(&mutex);
            if(done) break;
        }
    }
public:
    Live() { pthread_mutex_init(&mutex,nullptr); }
    ~Live() {
        if(running) {
            pthread_mutex_lock(&mutex);
            stop=true;
            pthread_mutex_unlock(&mutex);
            diag.cancel();
#ifdef SUPRAPRO_MOST
            manager.cancel();
#endif
            pthread_join(thread,nullptr);
        }
#ifdef SUPRAPRO_MOST
        // No writer on a Manager health check or cancelled pre-launch.
        checkpoint(true);
#endif
        pthread_mutex_destroy(&mutex);
    }
    void start() {
        const uint64_t now=nbt::app::monotonic_ms();
        drive.reset(now);
        audit.begin(now,nav.page,!options.grouped);
        session.singles=!options.grouped;
#ifdef SUPRAPRO_MOST
        audit.gatewayTrial=options.gatewayTrial;
        audit.manager.mode=options.transport;
        if(options.transport!=EngineConnection::Most) audit.manager.available=manager.init();
        haveCds=cds.init();
        if(haveCds) feeds.prime(cds);
        audit.cds=haveCds;
        if(options.reports)
            fileState=report.init(getenv("NBT_DATA_DIR"),now)?"Waiting":"No data folder";
#endif
        bool ready=diag.init();
#ifdef SUPRAPRO_MOST
        haveVehicle=ready;
        if(!ready) audit.manager.coreResult(Diag::kNoChannel);
        if(audit.manager.active()) {
            useManager();
            ready=audit.manager.available;
        }
#endif
        if(!ready) data.problem="No diagnostics channel";
        else if(pthread_create(&thread,nullptr,worker,this)) data.problem="Worker unavailable";
        else running=true;
    }
    void turn(int steps) {
        pthread_mutex_lock(&mutex);
        nav.turn(steps);
        audit.switchTo(nbt::app::monotonic_ms(),nav.page);
        if(nav.page!=TravelPage) travel.stop();
        pthread_mutex_unlock(&mutex);
    }
    void press() {
        if(nav.page==TravelPage) {
#ifdef SUPRAPRO_MOST
            // A speed change can arrive between the last frame and Push.
            char json[201];
            uint64_t sequence;
            if(haveCds && cds.read(feedNames[2],json,sizeof json,&sequence))
                feeds.observe(nbt::app::monotonic_ms(),sequence,feedNames[2],json);
#endif
            pthread_mutex_lock(&mutex);
            uint64_t now=nbt::app::monotonic_ms();
            travel.observeSpeed(feeds,now);
            travel.press(data,now);
            pthread_mutex_unlock(&mutex);
            return;
        }
        pthread_mutex_lock(&mutex);
        if(nav.press()) {
            bool fallback=session.fallback;
            session=Session{};
            session.singles=!options.grouped || (audit.manager.active() && !options.gatewayTrial);
            session.fallback=fallback;
        }
        audit.switchTo(nbt::app::monotonic_ms(),nav.page);
        pthread_mutex_unlock(&mutex);
    }
    bool draw(uint32_t *pixels) {
        pthread_mutex_lock(&mutex);
        Session stats=session;
        Tyres tyres;
#ifdef SUPRAPRO_MOST
        // Manager owns the separate engine descriptor. After handoff the
        // worker never touches the MOST socket again. Service Vehicle on
        // each frame even during a diagnostic timeout or recovery pause.
        if(haveVehicle && audit.manager.active()) {
            pthread_mutex_unlock(&mutex);
            if(haveCds) vehicleUnits.poll(cds,diag.tyres,nbt::app::monotonic_ms());
            diag.serviceTyres(); // bounded MSG_DONTWAIT drain and rate-limited empty Gets
            pthread_mutex_lock(&mutex);
            network=diag.snapshot();
        }
        tyres=network.tyres;
#endif
        View view=data.view(nbt::app::monotonic_ms());
        aux.apply(view.s,&view.info);
        pthread_mutex_unlock(&mutex);
#ifdef SUPRAPRO_MOST
        // Read the latest Manager event at display cadence, independent of a
        // pending MOST request. Keep the diagnostic rows and counters intact.
        if(haveCds) {
            char json[201];
            uint64_t sequence;
            for(const char *name:feedNames)
                if(cds.read(name,json,sizeof json,&sequence))
                    feeds.observe(view.s.time,sequence,name,json);
        }
#endif
        View dashboard=view;
        const uint64_t fromCds=feeds.apply(dashboard.s,view.info.at);
        drive.observe(dashboard.s,feeds.trail);
        tyres.apply(dashboard.s);
        trace.observe(dashboard.s,feeds.brake(view.s.time));
        HealthView healthView;
        pthread_mutex_lock(&mutex);
        travel.observeSpeed(feeds,view.s.time);
        TravelTest test=travel;
        audit.observe(feeds,dashboard.s,view.fresh);
        audit.selected(feeds,dashboard.s,view.info,fromCds);
        if(nav.page==HealthPage) {
            healthView=audit.summary(view.s.time,fileState);
            healthView.dashboard=liveNames[nav.dashboard];
            static_assert(RefreshCount==sizeof healthView.hz/sizeof *healthView.hz,"Check Health rate labels");
            for(unsigned i=0;i<RefreshCount;++i) healthView.hz[i]=audit.refresh[nav.dashboard][i].hz();
        }
        pthread_mutex_unlock(&mutex);
        return drawLive(pixels,(nav.page<FeedsPage || nav.page==TyresPage)?dashboard:view,
                        nav.page,options.units,stats,feeds,trace,test,tyres,options.overviewTyres,drive,options.advanced,healthView);
    }
};
}

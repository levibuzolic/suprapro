#pragma once
#include "manager_reader.h"
#include "parked_check.h"
#include <sys/stat.h>
#include "tyres.h"
#include "feeds.h"
#include "live_options.h"
#include "live_health.h"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>

namespace suprapro {
// Explicit schema. No sensor values, payloads, absolute times or identifiers
// from the vehicle are retained. One row per measurement, including siblings
// from a single successful group or pump feedback reply.
struct HealthSensor { unsigned ch; const char *name; };
static const HealthSensor healthSensors[]={
    {BOOST,"boost"},{RPM,"rpm"},{OIL,"oil"},{PRESSURE,"oil_pressure"},
    {COOLANT,"coolant"},{TRANS,"gearbox"},{INTAKE,"intake"},{AFR,"afr"},
    {SPEED,"speed"},{PEDAL,"accelerator"},{OUTSIDE,"outside"},
    {RADIATOR,"radiator"},{RADIATOR_FAN_REQUEST,"fan_request"},
    {TURBO_PUMP_ACTUAL,"turbo_pump_actual"},{TURBO_PUMP_CURRENT,"turbo_pump_current"},
    {TURBO_PUMP_TARGET,"turbo_pump_target"},{MANIFOLD,"manifold"},
    {RAIL_ACTUAL,"rail_actual"},{RAIL_TARGET,"rail_target"},
    {PRE_THROTTLE,"pre_throttle"},{FUEL_TEMP,"fuel_temp"}
};

struct HealthRow {
    double previous=0; // memory only, never serialized
    unsigned changes=0,unsupportedService=0;
    unsigned attempts=0,valid=0,timeouts=0,noMatch=0,rejected=0,nrc=0,invalid=0,late=0,other=0;
    uint64_t total=0,slowest=0,firstReceipt=0,first=0,last=0,gap=0;
    void sample(uint64_t sent,uint64_t received,const Reading &r,unsigned limit) {
        if(r.status==Diag::kCancelled) return;
        ++attempts;
        const uint64_t ms=received-sent;
        total+=ms;
        if(ms>slowest) slowest=ms;
        if(r.status==Diag::kTimeout) {
            if(r.issue==Issue::NoMatch) ++noMatch;
            else ++timeouts;
        } else if(r.status!=Diag::kOk) ++other;
        else if(r.issue==Issue::Rejected) {
            ++rejected;
            // 0x11 explicitly rejects the service. 0x31 can also be
            // conditional, so keep it in the ordinary rejection count.
            if(r.negativeCode==0x11) ++unsupportedService;
            nrc=r.negativeCode>0?unsigned(r.negativeCode):0;
        } else if(!r.valid) ++invalid;
        else if(ms>limit) ++late;
        else {
            if(!valid) { first=sent; firstReceipt=received; }
            else if(sent-last>gap) gap=sent-last;
            if(valid && r.value!=previous) ++changes;
            previous=r.value;
            last=sent;
            ++valid;
        }
    }
    void write(FILE *f,const char *name) const {
        fprintf(f,"sensor\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u",name,attempts,
                valid,timeouts,noMatch,rejected,nrc,invalid,late,other);
        for(uint64_t n:{attempts?total/attempts:0,slowest,first,last,gap})
            fprintf(f,"\t%llu",(unsigned long long)n);
        fprintf(f,"\n");
    }
};

// Engine sample timing on each page. Retain only aggregate intervals and
// forget the previous sample when leaving a page, even on a return visit.
static const HealthSensor refreshSensors[]={
    {BOOST,"boost"},{RPM,"rpm"},{PEDAL,"accelerator"},{PRESSURE,"oil_pressure"}
};
constexpr unsigned RefreshCount=sizeof refreshSensors/sizeof *refreshSensors;
struct PageRefresh {
    unsigned valid=0,intervals=0;
    uint64_t spanMs=0,maxGapMs=0;
    double hz() const { return spanMs?1000.*intervals/spanMs:0.; }
    void add(uint64_t sent,uint64_t &last) {
        if(valid && last!=UINT64_MAX && sent>last) {
            ++intervals;
            spanMs+=sent-last;
            if(sent-last>maxGapMs) maxGapMs=sent-last;
        }
        ++valid;
        last=sent;
    }
};

struct Health {
    ManagerPath manager;
    bool gatewayTrial=false;
    unsigned groupSlow=0,groupRecovered=0,groupRerouted=0;
    // Count resolved dashboard snapshots, never infer a new sensor sample
    // from rendering the same observation on multiple frames.
    struct Selection {
        unsigned engine=0,events=0,missing=0;
        uint64_t maxAge=0;
    } selections[3];
    void selected(const Feeds &feeds,const snapshot &s,const Diagnostics &info,uint64_t fromCds) {
        const unsigned channels[]={PEDAL,RPM,SPEED};
        for(unsigned i=0;i<3;++i) {
            auto &row=selections[i];
            const unsigned ch=channels[i];
            if(!(s.valid&BIT(ch))) { ++row.missing; continue; }
            const bool event=(fromCds&BIT(ch))!=0;
            if(event) ++row.events;
            else ++row.engine;
            uint64_t age=event?feeds.age(s.time,feedNames[i]):s.time-info.at[ch];
            if(age>row.maxAge) row.maxAge=age;
        }
    }
    BackgroundStats background;
    uint64_t start=0,pageSince=0,pageMs[LivePages]={},wheelMask=0;
    LivePage page=OverviewPage;
    HealthRow row[CHANNELS]={};
    PageRefresh refresh[LivePages][RefreshCount]={};
    uint64_t lastOnPage[RefreshCount]={};
    unsigned events[7]={},levels=0,gearChanges=0;
    unsigned groups=0,misses=0,busy=0,leaseErrors=0,afrRange=0;
    unsigned afrZero=0,afrAllOnes=0,afrBelow=0,afrAbove=0,afrBadLength=0;
    unsigned pumpCurrentUnavailable=0,pumpFeedbackBadLength=0,pumpTargetBadLength=0;
    unsigned trips=0,recovered=0;
    bool hadSignal=false,lost=false,single=false,fallback=false;
    bool cds=false,worker=false;
    void begin(uint64_t now,LivePage first,bool singles) {
        start=pageSince=now;
        page=first;
        for(auto &last:lastOnPage) last=UINT64_MAX;
        single=singles;
    }
    void switchTo(uint64_t now,LivePage next) {
        if(page==next) return;
        for(auto &last:lastOnPage) last=UINT64_MAX;
        if(now>=pageSince) pageMs[page]+=now-pageSince;
        pageSince=now;
        page=next;
    }
    uint64_t durationMs(LivePage which,uint64_t now) const {
        return pageMs[which]+(which==page && now>=pageSince?now-pageSince:0);
    }
    void observe(const Feeds &f,const snapshot &s,unsigned fresh) {
        wheelMask|=s.valid&WHEEL_BITS;
        for(int i=0;i<7;++i) events[i]=f.samples(feedNames[i]);
        levels=f.levels;
        gearChanges=f.gearChanges;
        if(fresh) {
            if(lost) ++recovered;
            lost=false;
            hadSignal=true;
        } else if(hadSignal && !lost) {
            ++trips;
            lost=true;
        }
    }
    void sample(unsigned ch,uint64_t sent,uint64_t now,const Reading &r) {
        if(sent<start || now<sent) return;
        if(r.status==Diag::kOk) {
            if(ch==AFR && r.issue==Issue::OutOfRange) {
                ++afrRange;
                switch(r.afrDetail) {
                case AfrDetail::Zero: ++afrZero; break;
                case AfrDetail::AllOnes: ++afrAllOnes; break;
                case AfrDetail::BelowRange: ++afrBelow; break;
                case AfrDetail::AboveRange: ++afrAbove; break;
                case AfrDetail::None: break;
                }
            }
            if(r.issue==Issue::BadLength) {
                if(ch==AFR) ++afrBadLength;
                if(ch==TURBO_PUMP_ACTUAL) ++pumpFeedbackBadLength;
                if(ch==TURBO_PUMP_TARGET) ++pumpTargetBadLength;
            }
            // Only the FF current sentinel invalidates the secondary
            // measurement in a successfully decoded pump feedback reply.
            if(ch==TURBO_PUMP_ACTUAL && r.valid && !r.secondaryValid) ++pumpCurrentUnavailable;
        }
        const unsigned limit=instrument(ch)?lifetime(ch):
            (ch==MANIFOLD || ch==RAIL_TARGET || ch==RAIL_ACTUAL)?2000:5000;
        const unsigned before=row[ch].valid;
        row[ch].sample(sent-start,now-start,r,limit);
        // An exchange that crossed a turn still belongs to the session.
        if(row[ch].valid!=before && sent>=pageSince) {
            for(unsigned i=0;i<RefreshCount;++i)
                if(refreshSensors[i].ch==ch) refresh[page][i].add(sent,lastOnPage[i]);
        }
        if(ch==TURBO_PUMP_ACTUAL) {
            Reading amps=r;
            amps.valid=r.valid && r.secondaryValid;
            amps.value=r.secondary;
            row[TURBO_PUMP_CURRENT].sample(sent-start,now-start,amps,limit);
        }
    }
    HealthView summary(uint64_t now,const char *state) const {
        HealthView h;
        h.state=state;
        h.seconds=unsigned((now-start)/1000);
        h.groups=groups; h.misses=misses; h.busy=busy;
        h.lost=trips; h.recovered=recovered;
        uint64_t total=0;
        for(auto &s:healthSensors) {
            auto &r=row[s.ch];
            if(r.valid) { if(instrument(s.ch)) ++h.core; else ++h.detail; }
            else if(!r.attempts) ++h.untested;
            else if(r.unsupportedService==r.attempts) ++h.unsupported;
            else ++h.unavailable;
            h.attempts+=r.attempts;
            h.valid+=r.valid;
            h.timeouts+=r.timeouts;
            h.noMatch+=r.noMatch;
            h.invalid+=r.invalid;
            h.late+=r.late;
            h.rejected+=r.rejected;
            if(r.slowest>h.maxMs) h.maxMs=unsigned(r.slowest);
            total+=r.total;
        }
        if(h.attempts) h.meanMs=unsigned(total/h.attempts);
        for(auto count:events) if(count) ++h.feeds;
        for(uint64_t bits=wheelMask;bits;bits&=bits-1) ++h.wheels;
        return h;
    }
    void write(FILE *f,uint64_t now,bool ended,const Tyres &t,const ParkedCheck *check=nullptr,unsigned build=0) const {
        fprintf(f,"suprapro-health\t1\n");
        auto metric=[&](const char *key,uint64_t count) {
            fprintf(f,"metric\t%s\t%llu\n",key,(unsigned long long)count);
        };
        if(check) check->write(f,start,build);
        manager.write(metric);
        background.write(metric);
        metric("elapsed_ms",now-start); metric("ended",ended);
        metric("worker_started",worker); metric("car_data_open",cds);
        metric("signals.lost",trips); metric("signals.recovered",recovered);
        metric("lease.busy",busy); metric("lease.error",leaseErrors);
        metric("group.gateway_trial",gatewayTrial);
        metric("group.slow",groupSlow); metric("group.recovered",groupRecovered);
        metric("group.rerouted",groupRerouted);
        metric("group.success",groups); metric("group.failed",misses);
        metric("group.fallback",fallback); metric("group.single",single);
        metric("afr.out_of_range",afrRange);
        metric("afr.zero",afrZero); metric("afr.all_ones",afrAllOnes);
        metric("afr.below_range",afrBelow); metric("afr.above_range",afrAbove);
        metric("afr.bad_length",afrBadLength);
        metric("pump.current_unavailable",pumpCurrentUnavailable);
        metric("pump.feedback_bad_length",pumpFeedbackBadLength);
        metric("pump.target_bad_length",pumpTargetBadLength);
        metric("tyres.units",t.count(Tyres::Units)); metric("tyres.status",t.count(Tyres::Status));
        metric("tyres.pressure",t.count(Tyres::Pressure)); metric("tyres.temperature",t.count(Tyres::Temperature));
        metric("tyres.cds_units",t.cdsUnitReports());
        metric("tyres.cds_active",t.usingCdsUnits(now));
        metric("tyres.status_fresh",t.fresh(now,Tyres::Status));
        metric("tyres.status_available",t.available(now,Tyres::Status));
        metric("tyres.status_gap_ms",t.maxGap(Tyres::Status));
        metric("tyres.pressure_gap_ms",t.maxGap(Tyres::Pressure));
        metric("tyres.temperature_gap_ms",t.maxGap(Tyres::Temperature));
        metric("tyres.units_gap_ms",t.maxGap(Tyres::Units));
        metric("tyres.requested",t.requested); metric("tyres.sent",t.handedOff);
        metric("tyres.failed",t.failed); metric("tyres.other_source",t.otherSource);
        metric("tyres.wheels_seen",summary(now,"").wheels);
        const char *names[]={"feed.accelerator","feed.rpm","feed.speed","feed.acceleration",
                             "feed.brake","feed.clutch","feed.gear"};
        for(unsigned i=0;i<7;++i) metric(names[i],events[i]);
        for(unsigned i=0;i<3;++i) {
            const auto &r=selections[i];
            auto field=[&](const char *suffix,uint64_t n) {
                char key[64];
                snprintf(key,sizeof key,"%s.%s",names[i],suffix);
                metric(key,n);
            };
            field("engine_frames",r.engine); field("cds_frames",r.events);
            field("missing_frames",r.missing); field("max_age_ms",r.maxAge);
        }
        metric("clutch.distinct",levels); metric("gear.changes",gearChanges);
        metric("refresh.version",1);
        // Stable report keys survive display renames (e.g. Feeds -> Sources).
        static const char *const pageKeys[]={
            "overview","sprint","grip","apex","orbit","shift","trace","vector",
            "cooling","fuel","drive","feeds","signals","session","health","tyres",
            "manual","travel","daily","sport","track"
        };
        static_assert(sizeof pageKeys/sizeof *pageKeys==LivePages,"Missing health page key");
        for(int i=0;i<LivePages;++i) {
            const char *name=pageKeys[i];
            char key[64];
            snprintf(key,sizeof key,"page.%s_ms",name);
            metric(key,durationMs(LivePage(i),now));
            for(unsigned j=0;j<RefreshCount;++j) {
                const auto &r=refresh[i][j];
                if(!r.valid) continue;
                auto field=[&](const char *suffix,uint64_t count) {
                    snprintf(key,sizeof key,"refresh.%s.%s.%s",name,refreshSensors[j].name,suffix);
                    metric(key,count);
                };
                field("valid",r.valid); field("intervals",r.intervals);
                field("span_ms",r.spanMs); field("max_gap_ms",r.maxGapMs);
            }
        }
        for(auto &s:healthSensors) {
            char key[64];
            snprintf(key,sizeof key,"changes.%s",s.name);
            metric(key,row[s.ch].changes);
            snprintf(key,sizeof key,"unsupported_service.%s",s.name);
            metric(key,row[s.ch].unsupportedService);
            if(check && row[s.ch].valid) {
                snprintf(key,sizeof key,"check.first.%s",s.name);
                metric(key,row[s.ch].firstReceipt);
            }
            if(check) for(unsigned i=0;i<ParkedCheck::Count;++i) {
                unsigned missing=check->data[i].missing[s.ch];
                if(!missing) continue;
                snprintf(key,sizeof key,"check.%s.missing.%s",ParkedCheck::phaseName(i),s.name);
                metric(key,missing);
            }
            row[s.ch].write(f,s.name);
        }
    }
};

// Worker-owned until join. One temporary file in Manager's private app
// directory. A failed write never replaces a complete report.
struct ReportFile {
    char latest[512]={},previous[512]={},temp[512]={};
    bool rotated=false;
    uint64_t due=0;
    bool init(const char *dir,uint64_t now) {
        if(!dir || *dir!='/') return false;
        auto path=[&](char *out,const char *name) {
            int n=snprintf(out,sizeof latest,"%s/suprapro-%s.tsv",dir,name);
            return n>0 && size_t(n)<sizeof latest;
        };
        if(!path(previous,"previous") || !path(temp,"writing") || !path(latest,"health")) {
            latest[0]=0;
            return false;
        }
        due=now+5000;
        return true;
    }
    // Dedicated check file. Ordinary launches never rotate or overwrite it.
    bool initCheck(const char *dir) {
        if(!init(dir,0)) return false;
        snprintf(latest,sizeof latest,"%s/suprapro-check.tsv",dir);
        snprintf(temp,sizeof temp,"%s/suprapro-stage.tsv",dir);
        rotated=true;
        return true;
    }
    unsigned nextRun() const {
        struct stat st;
        if(lstat(latest,&st)) return errno==ENOENT?1:0;
        if(!S_ISREG(st.st_mode) || st.st_size>65536 || st.st_nlink!=1) return 0;
        FILE *f=fopen(latest,"r");
        if(!f) return 0;
        char buf[64]={};
        unsigned n=0;
        bool ok=fgets(buf,sizeof buf,f) && !strcmp(buf,"suprapro-health\t1\n") &&
                fgets(buf,sizeof buf,f) && sscanf(buf,"metric\tcheck.run\t%9u",&n)==1;
        fclose(f);
        return ok && n && n<999999999?n+1:0;
    }
    template<class Reader>
    bool save(const Health &snapshot,const Tyres &t,const Reader &reader,uint64_t now,bool ended,const ParkedCheck *check=nullptr,unsigned build=0) {
        if(!latest[0]) return false;
        due=now+30000;
        if(unlink(temp) && errno!=ENOENT) return false;
        int fd=open(temp,O_WRONLY|O_CREAT|O_EXCL,0600);
        if(fd<0) return false;
        FILE *f=fdopen(fd,"w");
        if(!f) { close(fd); unlink(temp); return false; }
        snapshot.write(f,now,ended,t,check,build);
        reader.writeHealth(f);
        fprintf(f,"end\n");
        bool ok=fflush(f)==0 && !ferror(f);
        if(ok && check && fsync(fd)) ok=false;
        if(fclose(f)) ok=false;
        if(ok && !rotated) {
            if(rename(latest,previous) && errno!=ENOENT) ok=false;
            else rotated=true;
        }
        if(ok && !rename(temp,latest)) return true;
        unlink(temp);
        return false;
    }
};
}

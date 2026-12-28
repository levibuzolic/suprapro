#pragma once
#include "pedal.h"
#include "trail.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

namespace suprapro {

static const char *const feedNames[]={
    "driving.acceleratorPedal","engine.RPMSpeed","driving.speedActual",
    "driving.acceleration","driving.brakeContact","driving.clutchPedal","driving.gear"
};

// Called on the display thread. Manager exposes the most recent event per
// property. Count observed sequences, never frames or inferred missing events.
class Feeds {
    enum Id { Pedal, Revs, Speed, Motion, Contact, Clutch, Gear, Count };
    static_assert(sizeof feedNames/sizeof *feedNames==Count,"Missing CDS feed");
    static Id index(const char *name) {
        if(name) for(unsigned i=0;i<Count;++i)
            if(!strcmp(name,feedNames[i])) return Id(i);
        return Count;
    }
    struct Slot {
        uint64_t sequence=0,received=0;
        unsigned count=0;
        double value=0;
        bool seen=false,valid=false;
    };
    Slot slots[Count];
    bool clutchSeen[101]={};
    int codes[8]={};
    unsigned codeCount=0;
    bool haveX=false,haveY=false,awaitingRegistration=false;
    uint64_t motionTime=0;
    double x=0,y=0;

    // Same axes, signs and sentinel bounds as SupraLink cds_percent.h.
    // A car can supply only one axis. Keep it for numeric display, never
    // invent the other axis for the trail or combined magnitude.
    bool motion(uint64_t now,const pedal_json::parser &p,int root,double &g) {
        int axes=pedal_json::member(p,root,"acceleration");
        motionTime=now;
        haveX=pedal_json::number(p,axes,"lateral",-65,66.07,x);
        haveY=pedal_json::number(p,axes,"longitudinal",-65,66.07,y);
        if(haveX) x/=9.80665;
        if(haveY) y/=9.80665;
        trail.observe(now,haveX && haveY,x,y);
        if(!haveX || !haveY) return false;
        g=gm::length(x,y);
        return true;
    }

    bool decode(Id id,uint64_t now,const char *json,double &v) {
        if(id==Pedal) return pedal_json::position(json,v);
        pedal_json::parser p;
        const int root=pedal_json::parse(p,json);
        if(id==Motion) return motion(now,p,root,v);
        if(id==Clutch)
            return pedal_json::number(p,pedal_json::member(p,root,"clutchPedal"),"position",0,100,v) && v==int(v);
        if(id==Gear) return pedal_json::number(p,root,"gear",0,255,v) && v==int(v);
        // Manager's %hu and %d fields are integers. Reject error codes and
        // values outside the road car's display range before converting.
        const char *key=id==Revs?"RPMSpeed":id==Speed?"speedActual":"brakeContact";
        const int maximum=id==Revs?12000:id==Speed?400:100;
        return pedal_json::number(p,root,key,0,maximum,v) && v==int(v);
    }
    bool fresh(uint64_t now,Id id) const {
        if(id==Count) return false;
        const Slot &s=slots[id];
        // The SDK's shared speed subscription refreshes about once a second.
        // Other feeds are change events. A fixed file is not a heartbeat.
        static const unsigned maxAge[Count]={250,250,1250,gm::GapMs,1000,1000,1000};
        return s.valid && now>=s.received && now-s.received<=maxAge[id];
    }
public:
    sport::Trail trail;
    int clutchLow=100,clutchHigh=0;
    unsigned levels=0,gearChanges=0;

    const char *gearLabel() const {
        const char *labels[]={nullptr,"Possible neutral","Possible reverse",nullptr,
            "Possible 1st","Possible 2nd","Possible 3rd","Possible 4th","Possible 5th","Possible 6th"};
        int raw=int(slots[Gear].value);
        return slots[Gear].valid && raw>=0 && raw<10?labels[raw]:nullptr;
    }
    void gearHistory(char *out,size_t size) const {
        if(!size) return;
        out[0]=0;
        size_t used=0;
        for(unsigned i=0;i<codeCount;i++) {
            int n=snprintf(out+used,size-used,"%s%d",i?"  ":"",codes[i]);
            if(n<0 || size_t(n)>=size-used) return;
            used+=size_t(n);
        }
    }

    // Sample the bridge before the first render. An existing file may belong
    // to a previous launch. Its sequence is a baseline, never a reading.
    template<class Reader> void primeMotion(Reader &reader) {
        char json[201];
        uint64_t sequence;
        if(reader.read(feedNames[Motion],json,sizeof json,&sequence))
            observe(0,sequence,feedNames[Motion],json);
        else awaitingRegistration=true;
    }
    void observe(uint64_t now,uint64_t sequence,const char *name,const char *json) {
        Id id=index(name);
        if(id==Count) return;
        Slot &s=slots[id];
        if(s.seen && sequence==s.sequence) return;
        if(s.seen && sequence<s.sequence) {
            if(id!=Motion) return;
            // Manager recreated its slot. Break continuity and wait for an
            // advancing sequence rather than waiting for the old high-water mark.
            haveX=haveY=s.valid=false;
            trail.clear();
            s.sequence=sequence;
            return;
        }
        const bool first=!s.seen;
        s.seen=true;
        s.sequence=sequence;
        // The registration-time acceleration notification may be cached.
        if(first && id==Motion && (!awaitingRegistration || sequence<=1)) return;
        double value=0;
        s.valid=decode(id,now,json,value);
        if(!s.valid) return;
        if(id==Clutch) {
            int v=int(value);
            if(!clutchSeen[v]) { clutchSeen[v]=true; ++levels; }
            if(v<clutchLow) clutchLow=v;
            if(v>clutchHigh) clutchHigh=v;
        }
        if(id==Gear && (!s.count || s.value!=value)) {
            if(s.count && gearChanges<UINT_MAX) ++gearChanges;
            if(codeCount==8) {
                memmove(codes,codes+1,7*sizeof *codes);
                --codeCount;
            }
            codes[codeCount++]=int(value);
        }
        s.value=value;
        s.received=now;
        if(s.count<UINT_MAX) ++s.count;
    }

    void apply(snapshot &s) const {
        if(fresh(s.time,Pedal)) put(&s,PEDAL,slots[Pedal].value);
        if(fresh(s.time,Revs)) put(&s,RPM,slots[Revs].value);
        // CDS reports km/h. The dashboard stores mph and converts on display.
        if(fresh(s.time,Speed)) put(&s,SPEED,slots[Speed].value/1.609344);
    }
    // Preserve the raw level for parked checks. It is not brake pressure.
    int brake(uint64_t now) const {
        if(!fresh(now,Contact)) return -1;
        // Observed on NBTevo_T23235J. Preserve the raw codes in Feeds.
        // These are not percentages. Unknown encodings are unavailable.
        switch(int(slots[Contact].value)) {
        case 0: case 16: return 0;
        case 1: case 3: case 19: case 23: return 1;
        default: return -1;
        }
    }
    bool lateral(uint64_t now,double &g) const {
        if(!haveX || now<motionTime || now-motionTime>gm::GapMs) return false;
        g=x;
        return true;
    }
    bool longitudinal(uint64_t now,double &g) const {
        if(!haveY || now<motionTime || now-motionTime>gm::GapMs) return false;
        g=y;
        return true;
    }
    bool active(uint64_t now,const char *name) const { return fresh(now,index(name)); }
    unsigned samples(const char *name) const {
        Id id=index(name);
        return id==Count?0:slots[id].count;
    }
    unsigned age(uint64_t now,const char *name) const {
        Id id=index(name);
        if(id==Count || !slots[id].count || now<slots[id].received) return UINT_MAX;
        uint64_t delta=now-slots[id].received;
        return delta>=UINT_MAX?UINT_MAX:unsigned(delta);
    }
    double latest(const char *name) const {
        Id id=index(name);
        return id==Count?0:slots[id].value;
    }
};
} // namespace suprapro

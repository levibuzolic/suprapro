// Virtual time only. No Manager sockets, no vehicle.
#include "telemetry.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace suprapro;

static void states() {
    Telemetry engine;
    auto check=[&](uint64_t now,const char *text) {
        View v=engine.view(now);
        assert(!strcmp(v.status,text));
    };
    check(0,"Waiting for engine");
    engine.update(BOOST,0,2000,{Diag::kTimeout});
    check(2000,"Waiting for engine");
    engine.update(AFR,2050,2070,{Diag::kOk,0,false,Issue::OutOfRange});
    check(2070,"Waiting for engine");
    // A late sample cannot establish the connection. Zero RPM can.
    engine.update(RPM,2100,3200,{Diag::kOk,0,true});
    check(3200,"Waiting for engine");
    engine.update(RPM,3300,3320,{Diag::kOk,0,true});
    check(3320,"DME connected");
    engine.update(BOOST,3330,3350,{Diag::kTimeout});
    check(4300,"DME connected");
    check(4301,"Reconnecting");
    engine.update(AFR,4400,4420,{Diag::kOk,0,false,Issue::OutOfRange});
    check(4420,"Reconnecting");
    engine.update(RPM,4500,4520,{Diag::kBusy});
    check(4520,"Gateway busy");
    engine.update(RPM,4820,6820,{Diag::kTimeout});
    check(6820,"Reconnecting");
    engine.update(RPM,6900,6920,{Diag::kOk,810,true});
    check(6920,"DME connected");
    engine.update(BOOST,6950,6970,{Diag::kRefused});
    check(6970,"Access refused");
}

static void sleepAndWake() {
    Schedule schedule;
    const Reading ok={Diag::kOk,0,true};
    auto turn=[&](uint64_t now,unsigned delay,Reading r) {
        assert(!schedule.waiting(now));
        const scalar *next=schedule.next(now);
        assert(next);
        schedule.complete(next->channel,now,now+delay,r);
        schedule.managerResult(next->channel,now+delay,r);
        return next->channel;
    };
    unsigned first=turn(0,2000,{Diag::kTimeout});
    turn(2050,20,ok);
    assert(schedule.due[first]==7000); // isolated timeout still backs off
    unsigned failed=turn(2100,2000,{Diag::kTimeout});
    unsigned failed2=turn(4150,2000,{Diag::kTimeout});
    assert(schedule.waiting(7149));
    unsigned failed3=turn(7150,2000,{Diag::kTimeout});
    assert(schedule.waiting(11149));
    turn(11150,20,ok);
    assert(!schedule.waiting(11170));
    for(unsigned ch:{failed,failed2,failed3}) {
        assert(schedule.due[ch]<=11170);
        assert(schedule.due[ch]>=schedule.last[ch]+instrument(ch)->interval);
    }
    // First isolated loss after recovery cannot put the worker to sleep.
    turn(11200,2000,{Diag::kTimeout});
    assert(!schedule.waiting(13200));
    turn(13250,20,{Diag::kOk,0,false,Issue::Rejected});
    assert(!schedule.waiting(13270));
}

// A long first wait followed by an outage and a second wake. Full 2 s
// timeouts and 20 ms replies model the observed gateway timings.
static void cycle() {
    Telemetry engine;
    Schedule schedule;
    unsigned first=0,second=0,misses=0;
    for(unsigned now=0;now<105000;) {
        if(schedule.waiting(now)) { now+=RequestGap; continue; }
        const scalar *next=schedule.next(now);
        if(!next) { now+=RequestGap; continue; }
        const bool asleep=now<70000 || (now>=80000 && now<95000);
        unsigned done=now+(asleep?2000:20);
        Reading r=asleep?Reading(Diag::kTimeout):Reading(Diag::kOk,0,true);
        schedule.complete(next->channel,now,done,r);
        schedule.managerResult(next->channel,done,r);
        engine.update(next->channel,now,done,r);
        if(asleep) {
            ++misses;
            if(done<70000) assert(!strcmp(engine.view(done).status,"Waiting for engine"));
            if(done>85000) assert(!strcmp(engine.view(done).status,"Reconnecting"));
        } else {
            if(!first) first=done;
            if(done>95000 && !second) second=done;
            assert(!strcmp(engine.view(done).status,"DME connected"));
        }
        now=done+RequestGap;
    }
    assert(first>=70000 && first<=74020 && second>=95000 && second<=99020);
    assert(misses<=25);
}

int main() {
    states();
    sleepAndWake();
    cycle();
    puts("Passed engine state, Manager timeout pacing and recovery tests");
}

// Synthetic clock and local reports only. No SDK connection or vehicle input.
#include "health.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <string>

using namespace suprapro;

static const Reading good(Diag::kOk,1234,true);
static const uint64_t launch=900000,beginAt=launch+2000;

struct Run {
    Navigation nav{SportPage};
    ParkedCheck check;
    Tyres tyres;
    uint64_t now=beginAt;
    Run() {
        nav.layout(1);
        nav.open(false);
        check.tilts=3;
        check.turns=5;
        check.begin(now,nav);
        assert(check.active() && check.dirty && check.remaining()==60);
        assert(!nav.menu && nav.page==DailyPage);
    }
    void tick(unsigned ms,bool parked=true,uint64_t mask=UINT64_MAX,unsigned core=1) {
        now+=ms;
        snapshot s={};
        s.time=now;
        s.valid=mask&~WHEEL_BITS;
        tyres.apply(s);
        check.frame(now,nav,parked,core,s,tyres);
    }
};

static void timing() {
    Run r;
    auto &c=r.check;
    const LivePage pages[]={DailyPage,SportPage,TrackPage,CoolingPage,FuelPage,TyresPage};
    const unsigned lengths[]={12000,6000,6000,15000,15000,6000};
    for(unsigned i=0;i<6;++i) {
        assert(c.active() && c.index==i && r.nav.page==pages[i]);
        assert(c.since==r.now && c.dirty);
        c.dirty=false;
        // Ignore late arrivals from the previous page and cancelled exchanges.
        c.exchange(r.now-1,Diag::kViaGateway,good);
        c.exchange(r.now,Diag::kViaMost,Reading(Diag::kCancelled));
        c.exchange(r.now,Diag::kViaGateway,Reading(Diag::kBusy));
        c.exchange(r.now,Diag::kViaMost,good);
        auto &p=c.data[i];
        assert(p.attempts==2 && p.valid==1 && p.gateway==1 && p.most==1 && p.busy==1);
        if(i==5) {
            const uint8_t status[]={0,0,0xa0,0,0},psi[]={1,84,1,85,1,86,1,88};
            const uint8_t temp[]={0,72,0,54,0,126,0,36};
            r.tyres.observeCdsUnits(r.now,3,2);
            r.tyres.observe(r.now,Tyres::Status,status,sizeof status);
            r.tyres.observe(r.now,Tyres::Pressure,psi,sizeof psi);
            r.tyres.observe(r.now,Tyres::Temperature,temp,sizeof temp);
        }
        // First frame lacks the core or one required detail. Then run at 20 Hz.
        const uint64_t missing=i==3?BIT(TURBO_PUMP_CURRENT):i==4?BIT(RAIL_TARGET):UINT64_MAX;
        r.tick(50,true,~missing,0);
        for(unsigned ms=100;ms<lengths[i];ms+=50) r.tick(50);
        assert(c.active() && !c.dirty && c.index==i && p.ms==lengths[i]-50);
        r.tick(57); // each new phase starts on the actual boundary frame
        assert(c.dirty && p.ms==lengths[i]+7 && p.maxFrame==57);
        assert(p.frames==lengths[i]/50 && p.engine==p.frames-1);
        if(i==3) assert(p.missing[TURBO_PUMP_CURRENT]==1 && !p.missing[TURBO_PUMP_ACTUAL]);
        if(i==4) assert(p.missing[RAIL_TARGET]==1 && !p.missing[RAIL_ACTUAL]);
        if(i==5) {
            assert(p.wheels==p.frames && p.complete==p.frames);
            assert(p.fresh==Tyres::FreshMs/50 && p.fresh<p.wheels);
        } else assert(p.complete==p.frames-1 && !p.wheels);
    }
    assert(c.result==ParkedCheck::Complete && !c.active() && !c.remaining());
    assert(c.last-c.start==60042 && r.nav.page==SportPage && r.nav.tiles());
    c.end(ParkedCheck::Cancelled,r.nav);
    c.exchange(r.now,Diag::kViaGateway,good);
    r.tick(50,false);
    assert(c.result==ParkedCheck::Complete && c.data[5].attempts==2 && c.data[5].frames==120);
}

static void stops() {
    Run r;
    auto &c=r.check;
    r.tick(500);
    assert(c.active() && c.data[0].maxFrame==500);
    r.tick(501);
    assert(c.result==ParkedCheck::Interrupted && c.data[0].frames==1);
    c.begin(r.now,r.nav);
    r.tick(50);
    r.now-=2;
    r.tick(1);
    assert(c.result==ParkedCheck::Interrupted && c.data[0].frames==1);
    c.begin(r.now,r.nav);
    for(int i=0;i<23;++i) r.tick(500);
    r.tick(500,false); // movement or loss of stationary evidence at the boundary
    assert(c.result==ParkedCheck::NoStationary && !c.active() && c.index==0);
    assert(c.data[0].ms==11500 && c.data[0].frames==23 && r.nav.page==SportPage);
    c.begin(r.now,r.nav);
    c.dirty=false;
    c.end(ParkedCheck::Cancelled,r.nav);
    assert(c.dirty && !c.active() && c.result==ParkedCheck::Cancelled);
    assert(c.data[0].frames==0 && c.last==c.start && r.nav.tiles());
}

struct Reader { void writeHealth(FILE *) const {} };
static std::string contents(const char *path) {
    std::ifstream f(path);
    assert(f);
    return std::string(std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>());
}

static void persistence() {
    char dir[]="/tmp/suprapro-check-XXXXXX";
    assert(mkdtemp(dir));
    ReportFile file,normal;
    assert(file.initCheck(dir) && normal.init(dir,launch));
    Health health;
    health.begin(launch,DailyPage,false);
    health.sample(RPM,launch+100,launch+127,good);
    Run r;
    auto &c=r.check;
    c.run=file.nextRun();
    assert(c.run==1);
    ++c.tilts;
    c.turns+=2;
    r.tick(50);
    auto save=[&] { return file.save(health,r.tyres,Reader{},r.now,false,&c,26); };
    assert(save());
    const std::string first=contents(file.latest);
    assert(first.find("suprapro-health\t1\nmetric\tcheck.run\t1\n")==0);
    assert(first.find("metric\tcheck.result\t0\n")!=std::string::npos);
    c.end(ParkedCheck::Cancelled,r.nav);
    // A blocked staging path must leave the previous snapshot intact.
    assert(!mkdir(file.temp,0700) && !save() && contents(file.latest)==first);
    assert(!rmdir(file.temp) && save() && access(file.temp,F_OK)!=0);
    const std::string last=contents(file.latest);
    for(const char *field:{"run\t1","version\t1","result\t2","build\t26","start_ms\t2000",
                           "duration_ms\t50","daily.frames\t1","tyres.frames\t0","tilts\t4",
                           "turns\t7","test_tilts\t1","test_turns\t2","first.rpm\t127"})
        assert(last.find(std::string("metric\tcheck.")+field+"\n")!=std::string::npos);
    assert(last.find("check.first.oil")==std::string::npos && last.substr(last.size()-4)=="end\n");
    assert(normal.save(health,r.tyres,Reader{},r.now,true));
    assert(contents(normal.latest).find("check.")==std::string::npos && contents(file.latest)==last);
    ReportFile reopened;
    assert(reopened.initCheck(dir) && reopened.nextRun()==2);
    c.begin(r.now,r.nav);
    assert(!c.run && !c.data[0].frames);
    c.run=reopened.nextRun();
    assert(reopened.save(health,r.tyres,Reader{},r.now,false,&c,26) && reopened.nextRun()==3);
    assert(!unlink(file.latest) && !unlink(normal.latest) && !rmdir(dir));
}

int main() {
    timing();
    stops();
    persistence();
    puts("Passed parked check timing, coverage, safety stops and report persistence");
}

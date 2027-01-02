#include "feeds.h"
#include <cassert>
#include <cmath>
#include <initializer_list>

using namespace suprapro;

static void scalars() {
    Feeds f;
    const char *pedal=feedNames[0],*rpm=feedNames[1],*speed=feedNames[2];
    for(const char *name:feedNames) {
        assert(!f.active(0,name) && !f.samples(name) && f.age(0,name)==UINT_MAX);
    }
    f.observe(0,4,nullptr,nullptr);
    f.observe(0,5,"engine.other",R"({"RPMSpeed":999})");
    assert(!f.samples(rpm) && !f.samples(nullptr) && !f.active(5,"unknown"));
    f.observe(1000,1,pedal,R"({"acceleratorPedal":{"position":32,"ecoPosition":7}})");
    f.observe(1000,1,rpm,R"({"RPMSpeed":2790})");
    f.observe(1000,1,speed,R"({"speedActual":92})");
    f.observe(1100,1,speed,R"({"speedActual":127})");
    f.observe(1200,1,rpm,nullptr);
    assert(f.samples(speed)==1 && f.latest(speed)==92 && f.latest(pedal)==32);
    assert(f.age(1200,rpm)==200 && f.age(500,rpm)==UINT_MAX);
    snapshot s={};
    uint64_t at[CHANNELS]={};
    s.time=999;
    f.apply(s,at);
    assert(!s.valid);
    s.time=1250;
    f.apply(s,at);
    assert(s.valid==(BIT(PEDAL)|BIT(RPM)|BIT(SPEED)));
    assert(std::abs(s.value[SPEED]*1.609344-92)<1e-8);
    assert(s.value[PEDAL]==32 && s.value[RPM]==2790);
    s.time=1251;
    at[PEDAL]=at[RPM]=1250;
    put(&s,PEDAL,44);
    put(&s,RPM,2000);
    put(&s,SPEED,20);
    f.apply(s,at);
    assert(s.value[PEDAL]==44 && s.value[RPM]==2000 && s.value[SPEED]>50);
    assert(f.active(2250,speed) && !f.active(2251,speed));
    s.time=2251;
    at[SPEED]=2100;
    put(&s,SPEED,30);
    f.apply(s,at);
    assert(s.value[SPEED]==30);
    f.observe(2300,2,rpm,R"({"RPMSpeed":0})");
    f.observe(2300,2,speed,R"({"speedActual":0})");
    s.time=2300;
    f.apply(s,at);
    assert(s.value[RPM]==0 && s.value[SPEED]==0);
    f.observe(2301,3,rpm,R"({"RPMSpeed":65535})");
    f.observe(2301,3,speed,R"({"speedActual":-1})");
    assert(!f.active(2301,rpm) && !f.active(2301,speed));
    assert(f.age(2301,rpm)==1 && f.samples(rpm)==2);
    f.observe(2301,4,rpm,R"({"RPMSpeed":3.5})");
    f.observe(2301,4,speed,R"({"speedActual":55,"error":0})");
    assert(!f.active(2301,rpm) && !f.active(2301,speed));
    f.observe(2302,5,rpm,nullptr);
    f.observe(2302,5,speed,R"({"speedActual":500})");
    assert(f.samples(rpm)==2 && f.samples(speed)==2);
}

static void arbitration() {
    Feeds f;
    f.observe(1000,2,feedNames[0],R"({"acceleratorPedal":{"position":75}})");
    f.observe(1000,2,feedNames[1],R"({"RPMSpeed":4100})");
    f.observe(1000,2,feedNames[2],R"({"speedActual":18})");
    uint64_t at[CHANNELS]={};
    auto engine=[&](uint64_t now,uint64_t sent) {
        snapshot s={};
        s.time=now;
        put(&s,PEDAL,10);
        put(&s,RPM,1200);
        put(&s,SPEED,0);
        at[PEDAL]=at[RPM]=at[SPEED]=sent;
        f.apply(s,at);
        return s;
    };
    for(auto sent:{1000,1050}) {
        auto s=engine(1100,sent);
        assert(s.value[PEDAL]==10 && s.value[RPM]==1200 && s.value[SPEED]==0);
    }
    auto recent=engine(1100,950);
    assert(recent.value[PEDAL]==75 && recent.value[RPM]==4100);
    assert(std::abs(recent.value[SPEED]*1.609344-18)<1e-8);
    auto expired=engine(1251,950);
    assert(expired.valid==BIT(SPEED));
    assert(!engine(2251,950).valid);
    auto recovered=engine(2275,2260);
    assert(recovered.valid==(BIT(SPEED)|BIT(RPM)|BIT(PEDAL)) && recovered.value[SPEED]==0);
    // Each channel has its own age. No older event may replace a newer
    // engine reading, even when that reading is no longer available.
    auto mixed=engine(1200,1100);
    mixed.valid&=~BIT(RPM);
    at[PEDAL]=999;
    f.apply(mixed,at);
    assert(mixed.value[PEDAL]==75 && !(mixed.valid&BIT(RPM)) && mixed.value[SPEED]==0);
    f.observe(2300,3,feedNames[2],R"({"speedActual":9})");
    f.observe(2400,4,feedNames[2],R"({"speedActual":65535})");
    assert(!(engine(2410,2260).valid&BIT(SPEED)));
    assert(engine(2410,2350).valid&BIT(SPEED));
    assert(f.moving(3550) && !f.moving(3551));
}

static void baseline() {
    struct Reader {
        bool read(const char *name,char *,size_t,uint64_t *out) {
            *out=44;
            return strcmp(name,feedNames[2])!=0;
        }
    } reader;
    Feeds f;
    f.prime(reader);
    const char *speed=feedNames[2],*rpm=feedNames[1];
    f.observe(1000,44,rpm,R"({"RPMSpeed":3500})");
    f.observe(1000,1,speed,R"({"speedActual":92})");
    assert(!f.samples(rpm) && !f.samples(speed));
    assert(!strcmp(f.state(1000,rpm),"Waiting"));
    f.observe(1100,45,rpm,R"({"RPMSpeed":500})");
    f.observe(1100,2,speed,R"({"speedActual":0})");
    assert(f.active(1100,rpm) && f.active(1100,speed));
    f.observe(1120,1,rpm,R"({"RPMSpeed":3500})");
    assert(!f.active(1120,rpm) && f.samples(rpm)==1);
    assert(!strcmp(f.state(1120,rpm),"Reset"));
    f.observe(1140,2,rpm,R"({"RPMSpeed":800})");
    f.observe(1160,45,rpm,R"({"RPMSpeed":500})");
    assert(!f.active(1160,rpm) && f.samples(rpm)==1);
    f.observe(1180,46,rpm,R"({"RPMSpeed":800})");
    assert(f.active(1180,rpm) && f.latest(rpm)==800);
    assert(!strcmp(f.state(1180,rpm),"Fresh") && !strcmp(f.state(1431,rpm),"Held"));
    f.observe(1440,47,rpm,nullptr);
    assert(!strcmp(f.state(1440,rpm),"Invalid"));
}

static void suspension() {
    struct Reader {
        bool read(const char *name,char *,size_t,uint64_t *out) {
            if(!strcmp(name,feedNames[2])) return false;
            *out=71;
            return true;
        }
    } reader;
    Feeds f;
    auto rpm=feedNames[1], speed=feedNames[2], axes=feedNames[3], gear=feedNames[6];
    const char *pair=R"({"acceleration":{"lateral":0,"longitudinal":2}})";
    f.observe(900,60,axes,pair);
    f.observe(950,61,axes,pair);
    f.observe(950,45,rpm,R"({"RPMSpeed":4500})");
    f.observe(950,5,speed,R"({"speedActual":18})");
    f.observe(950,4,gear,R"({"gear":5})");
    assert(f.trail.count && f.active(951,rpm) && f.moving(951));
    f.resume(reader);
    double g=0;
    assert(!f.trail.count && !f.lateral(960,g) && !f.longitudinal(960,g));
    assert(!f.moving(960) && f.samples(speed)==1 && f.samples(axes)==1);
    assert(!strcmp(f.state(960,rpm),"Reset"));
    f.observe(960,71,axes,pair);
    f.observe(960,71,rpm,R"({"RPMSpeed":4000})");
    f.observe(960,105,speed,R"({"speedActual":28})");
    assert(!f.active(960,rpm) && !f.moving(960) && !f.trail.count);
    snapshot s={};
    uint64_t at[CHANNELS]={};
    s.time=965;
    put(&s,SPEED,2);
    assert(!f.apply(s,at) && s.valid==BIT(SPEED) && s.value[SPEED]==2);
    f.observe(980,72,axes,pair);
    f.observe(980,72,gear,R"({"gear":6})");
    f.observe(980,72,rpm,R"({"RPMSpeed":1000})");
    f.observe(980,106,speed,R"({"speedActual":21})");
    assert(f.samples(rpm)==2 && f.active(980,rpm) && f.moving(980));
    assert(f.trail.count==1 && f.samples(axes)==2 && !f.gearChanges);
}

static void acceleration() {
    Feeds f;
    const char *a=feedNames[3];
    const char *pair=R"({"acceleration":{"lateral":-4.903325,"longitudinal":9.80665}})";
    struct Reader {
        uint64_t seq;
        bool read(const char *name,char *,size_t,uint64_t *out) {
            if(strcmp(name,feedNames[3])) return false;
            *out=seq;
            return seq!=0;
        }
    } reader={0};
    Feeds startup;
    startup.prime(reader);
    startup.observe(100,3,a,pair);
    assert(startup.active(100,a) && startup.samples(a)==1);
    reader.seq=870;
    Feeds restarted;
    restarted.prime(reader);
    restarted.observe(100,870,a,pair);
    assert(!restarted.samples(a));
    restarted.observe(125,871,a,pair);
    restarted.observe(150,1,a,pair);
    assert(!restarted.active(150,a) && !restarted.trail.count);
    restarted.observe(155,871,a,pair);
    assert(!restarted.active(155,a) && restarted.samples(a)==1);
    restarted.observe(160,1,a,pair);
    restarted.observe(175,2,a,pair);
    assert(restarted.samples(a)==2 && restarted.trail.count==1);
    f.observe(100,1,a,pair);
    f.observe(101,1,a,pair);
    assert(!f.active(101,a) && !f.samples(a) && !f.trail.count);
    f.observe(110,2,a,pair);
    f.observe(210,2,a,pair);
    double x=0,y=0;
    assert(f.active(360,a) && f.samples(a)==1 && f.trail.count==1 && f.trail.fresh(360));
    assert(f.lateral(360,x) && f.longitudinal(360,y));
    assert(std::abs(x+.5)<1e-8 && std::abs(y-1)<1e-8);
    assert(f.trail.at(0).x==x && f.trail.at(0).y==y);
    assert(std::abs(f.latest(a)-std::sqrt(1.25))<1e-8);
    assert(!f.active(361,a) && !f.lateral(361,x) && !f.trail.fresh(361));
    assert(!f.trail.held(360) && f.trail.held(361) && f.trail.held(1110) && !f.trail.held(1111));
    f.observe(370,3,a,pair);
    assert(f.trail.count==1 && f.samples(a)==2);
    f.observe(420,4,a,R"({"acceleration":{"lateral":0,"longitudinal":65535}})");
    assert(!f.active(420,a) && !f.trail.count && f.lateral(420,x) && x==0);
    assert(!f.longitudinal(420,y) && f.samples(a)==2 && f.age(420,a)==50);
    f.observe(430,5,a,R"({"acceleration":{"lateral":-66,"longitudinal":-9.80665}})");
    assert(!f.lateral(430,x) && f.longitudinal(430,y) && y<0 && !f.trail.count);
    f.observe(440,6,a,R"({"acceleration":{"lateral":0,"longitudinal":0}})");
    assert(f.active(440,a) && f.samples(a)==3 && f.latest(a)==0);
    f.observe(450,7,a,R"({"acceleration":{"lateral":0,"longitudinal":1,"lateral":0}})");
    assert(!f.active(450,a) && !f.lateral(450,x) && !f.longitudinal(450,y) && !f.trail.count);
}

static void contact() {
    Feeds f;
    const char *b=feedNames[4];
    assert(f.brake(0)==-1);
    f.observe(1,1,b,R"({"brakeContact":0})");
    assert(f.brake(1)==0 && f.samples(b)==1);
    f.observe(2,2,b,R"({"brakeContact":1})");
    assert(f.brake(2)==1 && f.samples(b)==2);
    f.observe(3,3,b,R"({"brakeContact":47})");
    assert(f.brake(1003)==-1 && f.latest(b)==47 && f.brake(1004)==-1);
    snapshot s={};
    uint64_t at[CHANNELS]={};
    s.time=3;
    f.apply(s,at);
    assert(!(s.valid&BIT(BRAKE)));
    f.observe(4,4,b,R"({"brakeContact":16})");
    assert(f.brake(4)==0);
    f.observe(5,5,b,R"({"brakeContact":19})");
    assert(f.brake(5)==1 && f.latest(b)==19);
    f.observe(6,6,b,R"({"brakeContact":23})");
    assert(f.brake(1006)==1 && f.brake(1007)==-1 && f.latest(b)==23);
    f.observe(1010,7,b,R"({"brakeContact":0})");
    assert(f.brake(1010)==0);
    f.observe(1015,8,b,R"({"brakeContact":3})");
    assert(f.brake(1015)==1 && f.latest(b)==3);
    unsigned seq=9;
    for(const char *bad:{R"({"brakeContact":255})",R"({"brakeContact":0.3})",
                          R"({"brakeContact":"1"})",R"({"brakeContact":1,"error":1})"}) {
        f.observe(1020,seq++,b,bad);
        assert(f.brake(1020)==-1 && f.samples(b)==8 && f.latest(b)==3);
    }
}

static void manual() {
    Feeds f;
    auto clutch=feedNames[5], gear=feedNames[6];
    assert(!f.gearLabel() && !f.levels);
    f.observe(1,1,clutch,R"({"clutchPedal":{"position":0}})");
    f.observe(2,2,clutch,R"({"clutchPedal":{"position":37}})");
    f.observe(3,3,clutch,R"({"clutchPedal":{"position":100}})");
    f.observe(4,3,clutch,R"({"clutchPedal":{"position":45}})");
    f.observe(5,4,clutch,R"({"clutchPedal":{"position":37}})");
    assert(f.clutchLow==0 && f.clutchHigh==100 && f.levels==3 && f.samples(clutch)==4);
    assert(f.active(1005,clutch) && !f.active(1006,clutch));
    f.observe(6,5,clutch,R"({"clutchPedal":{"position":255}})");
    assert(!f.active(6,clutch) && f.levels==3);
    char buf[72];
    for(int i=0;i<=9;i++) {
        snprintf(buf,sizeof buf,R"({"gear":%d})",i);
        f.observe(i,i+1,gear,buf);
        assert(bool(f.gearLabel())==(i!=0 && i!=3));
    }
    f.observe(10,11,gear,R"({"gear":9})");
    assert(f.gearChanges==9 && !strcmp(f.gearLabel(),"Possible 6th"));
    f.gearHistory(buf,sizeof buf);
    assert(!strcmp(buf,"2  3  4  5  6  7  8  9"));
    f.observe(11,12,gear,R"({"gear":-1})");
    assert(!f.active(11,gear) && !f.gearLabel() && f.gearChanges==9);
}

int main() {
    manual();
    scalars();
    arbitration();
    baseline();
    suspension();
    acceleration();
    contact();
}

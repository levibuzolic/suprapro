#include "feeds.h"
#include <cassert>
#include <initializer_list>
#include <string>

using namespace suprapro;

static const char *const pedal=feedNames[0];

static void fallback(const Feeds &feed,uint64_t now) {
    snapshot s={};
    s.time=now;
    uint64_t at[CHANNELS]={};
    put(&s,RPM,1240);
    feed.apply(s,at);
    assert(!feed.active(now,pedal) && s.valid==BIT(RPM));
    at[PEDAL]=now;
    put(&s,PEDAL,22);
    feed.apply(s,at);
    assert(s.valid==(BIT(RPM)|BIT(PEDAL)));
    assert(s.value[PEDAL]==22 && s.value[RPM]==1240);
}

static void sample(const Feeds &feed,uint64_t now,double percent) {
    snapshot s={};
    s.time=now;
    uint64_t at[CHANNELS]={};
    put(&s,RPM,1240);
    feed.apply(s,at);
    assert(feed.active(now,pedal) && s.valid==(BIT(RPM)|BIT(PEDAL)));
    assert(s.value[PEDAL]==percent && s.value[RPM]==1240);
}

int main() {
    const char *zero=R"({"acceleratorPedal":{"position":0,"ecoPosition":56}})";
    const char *full=R"({"acceleratorPedal":{"ecoPosition":0,"position":100}})";
    Feeds feed;
    fallback(feed,0);
    feed.observe(1000,0,pedal,zero);
    fallback(feed,999);
    sample(feed,1000,0);
    feed.observe(1200,0,pedal,full);
    sample(feed,1250,0);
    fallback(feed,1251);
    feed.observe(1300,3,pedal,full);
    feed.observe(1400,2,pedal,zero);
    fallback(feed,1400);
    feed.observe(1410,3,pedal,full);
    fallback(feed,1550);
    feed.observe(1600,4,pedal,R"({"position":94,"acceleratorPedal":{"ecoPosition":99,"position":32.5}})");
    sample(feed,1600,32.5);
    feed.observe(1700,5,pedal,R"( {"acceleratorPedal": { "position": 5e1 }} )");
    sample(feed,1700,50);

    uint64_t seq=6;
    for(const char *bad:{"", "null", "{}", R"({"position":15})",
            R"({"acceleratorPedal":{"ecoPosition":15}})",
            R"({"acceleratorPedal":{"position":null}})",
            R"({"acceleratorPedal":{"position":"13"}})",
            R"({"acceleratorPedal":{"position":false}})",
            R"({"acceleratorPedal":{"position":101}})",
            R"({"acceleratorPedal":{"position":-0.1}})",
            R"({"acceleratorPedal":{"position":65535}})",
            R"({"acceleratorPedal":{"position":1e999}})",
            R"({"acceleratorPedal":{"position":1,"position":2}})",
            R"({"acceleratorPedal":{"position":1,"pos\u0069tion":2}})",
            R"({"acceleratorPedal":{"position":1},"error":0})",
            R"({"acceleratorPedal":{"position":1})",
            R"({"acceleratorPedal":{"position":1}}x)"}) {
        feed.observe(1800,seq++,pedal,full);
        sample(feed,1800,100);
        feed.observe(1801,seq,pedal,bad);
        feed.observe(1802,seq++,pedal,zero);
        fallback(feed,1802);
    }
    feed.observe(1900,seq++,pedal,nullptr);
    fallback(feed,1900);
    std::string max=zero;
    max.resize(200,' ');
    feed.observe(2000,seq++,pedal,max.c_str());
    sample(feed,2000,0);
    max+=' ';
    feed.observe(2001,seq++,pedal,max.c_str());
    fallback(feed,2001);
}

#include "pedal.h"
#include <cassert>
#include <initializer_list>
#include <string>

using namespace suprapro;

static void fallback(const PedalFeed &feed,uint64_t now) {
    snapshot s={};
    s.time=now;
    put(&s,RPM,1240);
    assert(!feed.apply(s) && s.valid==BIT(RPM));
    put(&s,PEDAL,22);
    assert(!feed.apply(s) && s.valid==(BIT(RPM)|BIT(PEDAL)));
    assert(s.value[PEDAL]==22 && s.value[RPM]==1240);
}

static void sample(const PedalFeed &feed,uint64_t now,double percent) {
    snapshot s={};
    s.time=now;
    put(&s,RPM,1240);
    assert(feed.apply(s) && s.valid==(BIT(RPM)|BIT(PEDAL)));
    assert(s.value[PEDAL]==percent && s.value[RPM]==1240);
}

int main() {
    const char *zero=R"({"acceleratorPedal":{"position":0,"ecoPosition":56}})";
    const char *full=R"({"acceleratorPedal":{"ecoPosition":0,"position":100}})";
    PedalFeed feed;
    fallback(feed,0);
    feed.observe(1000,0,zero);
    fallback(feed,999);
    sample(feed,1000,0);
    feed.observe(1200,0,full);
    sample(feed,1250,0);
    fallback(feed,1251);
    feed.observe(1300,3,full);
    feed.observe(1400,2,zero);
    sample(feed,1550,100);
    fallback(feed,1551);
    feed.observe(1600,4,R"({"position":94,"acceleratorPedal":{"ecoPosition":99,"position":32.5}})");
    sample(feed,1600,32.5);
    feed.observe(1700,5,R"( {"acceleratorPedal": { "position": 5e1 }} )");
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
        feed.observe(1800,seq++,full);
        sample(feed,1800,100);
        feed.observe(1801,seq,bad);
        feed.observe(1802,seq++,zero);
        fallback(feed,1802);
    }
    feed.observe(1900,seq++,nullptr);
    fallback(feed,1900);
    std::string max=zero;
    max.resize(200,' ');
    feed.observe(2000,seq++,max.c_str());
    sample(feed,2000,0);
    max+=' ';
    feed.observe(2001,seq++,max.c_str());
    fallback(feed,2001);
}

#pragma once
#include "telemetry.h"

namespace suprapro {

// The only multi-identifier read. All three fields share one sample time.
// Keep the response atomic even when the last field is a sentinel.
struct EngineBatch {
    bool grouped=false,fallback=false;
    Reading rpm,pressure;

    Reading decode(const uint8_t *p,size_t size) {
        rpm=pressure=Reading{};
        if(size!=13) return {Diag::kOk,0,false,Issue::BadLength};
        const scalar &b=*instrument(BOOST),&r=*instrument(RPM),&o=*instrument(PRESSURE);
        auto matches=[&](unsigned i,const scalar &field) {
            return p[i]==uint8_t(field.id>>8) && p[i+1]==uint8_t(field.id);
        };
        if(p[0]!=0x62 || !matches(1,b) || !matches(5,r) || !matches(9,o))
            return {Diag::kOk,0,false,Issue::NoMatch};
        Reading boost=decodeScalar(b,p+3,2),speed=decodeScalar(r,p+7,2),oil=decodeScalar(o,p+11,2);
        if(!boost.valid || !speed.valid || !oil.valid)
            return {Diag::kOk,0,false,Issue::OutOfRange};
        rpm=speed;
        pressure=oil;
        return boost;
    }
};

// Direct MOST only. Compare elapsed service plus the mandatory pause.
// A protocol failure is terminal. A cost regression can be re-evaluated on
// a normal boost turn after collecting new individual readings.
class GroupTiming {
    unsigned singles[3]={},controls[5]={},cursor=0,slow=0,cooldown=15000;
    uint64_t retryAt=0;
    bool disabled=false;

    unsigned baseline() const {
        if(!controls[4]) return singles[0]+singles[1]+singles[2];
        // Other core reads keep the comparison current during grouped runs.
        unsigned sorted[5];
        for(unsigned i=0;i<5;++i) {
            unsigned j=i;
            while(j && sorted[j-1]>controls[i]) { sorted[j]=sorted[j-1]; --j; }
            sorted[j]=controls[i];
        }
        return 3*sorted[2];
    }
public:
    void resume() {
        // Preserve terminal protocol failures. Cost comparisons and priming
        // must use only exchanges from the new foreground interval.
        if(!disabled) *this=GroupTiming{};
    }
    bool fallback() const { return disabled || retryAt; }
    bool ready(uint64_t now) const {
        return !disabled && now>=retryAt && singles[0] && singles[1] && singles[2];
    }
    void single(unsigned ch,unsigned cost,bool valid) {
        if(ch==BOOST || ch==RPM || ch==PRESSURE)
            singles[ch==BOOST?0:ch==RPM?1:2]=valid?cost:0;
        else if(valid) controls[cursor++%5]=cost;
    }
    void group(uint64_t now,unsigned cost,bool valid) {
        if(!valid) { disabled=true; return; }
        if(uint64_t(cost)*10<uint64_t(baseline())*9) {
            slow=0;
            retryAt=0;
            cooldown=15000;
            return;
        }
        if(++slow<3 && !retryAt) return;
        retryAt=now+cooldown;
        if(cooldown<120000) cooldown*=2;
        for(auto &value:singles) value=0;
        for(auto &value:controls) value=0;
        cursor=slow=0;
    }
};
}

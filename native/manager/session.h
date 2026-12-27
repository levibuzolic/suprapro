#pragma once
#include "telemetry.h"
#include <limits.h>

namespace suprapro {

// In-memory request statistics only. Like Telemetry, date samples at send time.
struct Session {
    struct Row {
        unsigned attempts=0,valid=0,errors=0,slowestMs=0,intervalMs=0;
        uint64_t lastValidSent=0;
    };
    Row row[CHANNELS]={};
    unsigned afrOutOfRange=0;
    unsigned groups=0,groupMisses=0;
    bool fallback=false,singles=false;
    uint64_t start=0;
    bool started=false;

    void update(unsigned ch,uint64_t sent,uint64_t now,const Reading &result) {
        if(!instrument(ch)) return;
        if(!started) {
            start=sent;
            started=true;
        }
        Row &r=row[ch];
        ++r.attempts;
        const uint64_t elapsed=now>=sent?now-sent:0;
        if(elapsed>r.slowestMs) r.slowestMs=bounded(elapsed);
        if(result.status!=Diag::kOk || !result.valid || now<sent || elapsed>lifetime(ch)) {
            if(ch==AFR && result.status==Diag::kOk && result.issue==Issue::OutOfRange)
                ++afrOutOfRange;
            ++r.errors;
            return;
        }
        if(r.valid && sent>=r.lastValidSent) r.intervalMs=bounded(sent-r.lastValidSent);
        r.lastValidSent=sent;
        ++r.valid;
    }

private:
    static unsigned bounded(uint64_t ms) { return ms>UINT_MAX?UINT_MAX:unsigned(ms); }
};

} // namespace suprapro

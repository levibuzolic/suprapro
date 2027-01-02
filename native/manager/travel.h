#pragma once
#include "telemetry.h"
#include "canvas.h"
#include "feeds.h"

namespace suprapro {
// One explicit, short test per launch. The same lock guards Telemetry and
// this state. An in-flight reply after the driver leaves is discarded.
struct TravelTest {
    enum { Duration=30000, Interval=1000 };
    bool used=false,active=false,verified=false;
    uint64_t started=0,due=0,last=0;
    unsigned samples=0;
    double mm=0,low=0,high=0;
    char reason[64]={};
    const char *status="Park first, then press to test";

    // The engine worker owns zero-speed evidence. The display thread only
    // publishes a veto, never a substitute for two distinct engine replies.
    // Both methods run under the same lock as press(), ready() and accept().
    bool cdsMoving=false;
    unsigned zeros=0;
    uint64_t zeroAt=0,lastVeto=0;

    static bool freshZero(const Telemetry &d,uint64_t now) {
        return (d.current.valid&BIT(SPEED)) && d.current.value[SPEED]==0 &&
               now>=d.info.at[SPEED] && now-d.info.at[SPEED]<=lifetime(SPEED);
    }
    void observeSpeed(const Feeds &feeds,uint64_t now) {
        cdsMoving=feeds.moving(now);
        if(cdsMoving) {
            lastVeto=now;
            zeros=0;
            stop("Road speed indicates movement");
        }
    }
    void observeEngine(const Telemetry &d,uint64_t now) {
        uint64_t at=d.info.at[SPEED];
        if(cdsMoving || (lastVeto && at<=lastVeto) || !freshZero(d,now)) {
            zeros=0;
            stop("Speed changed or expired");
            return;
        }
        if(zeros && at==zeroAt) return;
        zeros=(zeros && at>zeroAt && now-zeroAt<=lifetime(SPEED))?2:1;
        zeroAt=at;
    }
    bool stationary(const Telemetry &d,uint64_t now) const {
        return !cdsMoving && zeros==2 && d.info.at[SPEED]==zeroAt && freshZero(d,now);
    }
    void stop(const char *why="Stopped") {
        if(active) { active=false; status=why; }
    }
    void press(const Telemetry &d,uint64_t now) {
        if(active) { stop(); return; }
        if(used) return;
        if(!stationary(d,now)) { status="Need two fresh zero speed readings"; return; }
        used=active=true;
        started=due=now;
        status="Checking DSC identity";
    }
    bool ready(const Telemetry &d,uint64_t now) {
        if(!active) return false;
        if(now<started || now-started>=Duration) stop("Test finished");
        else if(!stationary(d,now)) stop("Speed changed or expired");
        return active && now>=due;
    }
    void accept(const Telemetry &d,uint64_t sent,uint64_t now,const Reading &r) {
        if(!ready(d,now)) return;
        if(r.status!=Diag::kOk || r.issue!=Issue::None || r.valid!=verified) {
            const char *phase=verified?"Travel":"Identity";
            const char *why="Invalid reply";
            switch(r.status) {
            case Diag::kTimeout: why=r.issue==Issue::NoMatch?"No matching reply":"Timed out"; break;
            case Diag::kBusy: why="Gateway busy"; break;
            case Diag::kRefused: why="Access refused"; break;
            case Diag::kNoRoute: why="No route"; break;
            case Diag::kNoChannel: why="Channel unavailable"; break;
            case Diag::kCancelled: why="Cancelled"; break;
            case Diag::kMalformed: why="Malformed request"; break;
            default:
                if(r.issue==Issue::OutOfRange) why="Sensor unavailable";
                if(r.issue==Issue::Rejected) why=verified?"Rejected":"DSC mismatch";
                break;
            }
            if(r.negativeCode>=0)
                snprintf(reason,sizeof reason,"%s rejected (NRC 0x%02X)",phase,unsigned(r.negativeCode));
            else if(r.issue==Issue::BadLength)
                snprintf(reason,sizeof reason,"%s received %d of %d bytes",phase,r.payloadBytes,verified?8:3);
            else snprintf(reason,sizeof reason,"%s / %s",phase,why);
            stop();
            return;
        }
        due=sent+Interval;
        if(!verified) { verified=true; status="DSC verified"; return; }
        last=sent;
        mm=r.value;
        if(!samples || mm<low) low=mm;
        if(!samples || mm>high) high=mm;
        ++samples;
        status="Reading pedal travel";
    }
};

inline void drawTravel(Canvas &out,const TravelTest &t,const Feeds &feeds,uint64_t now) {
    char buf[64];
    out.text("Brake pedal travel",24,34,26,ink);
    out.text("Parked test   /   30 seconds",1256,34,19,muted,Right);
    out.box(22,65,606,344,surface,PanelRadius);
    out.box(644,65,614,344,surface,PanelRadius);
    out.text("TRAVEL",325,113,17,muted,Centre);
    const bool fresh=t.active && t.samples && now>=t.last && now-t.last<=1000;
    snprintf(buf,sizeof buf,"%.2f",t.mm);
    out.text(fresh?buf:"–",325,210,106,ink,Centre,true);
    out.text("mm",325,285,23,muted,Centre);
    out.text(t.reason[0]?t.reason:t.status,325,359,23,t.verified && !t.reason[0]?green:amber,Centre);
    const char *titles[]={"Raw brake contact","Minimum (mm)","Maximum (mm)","Samples"};
    for(int i=0;i<4;++i) {
        int y=113+62*i;
        out.text(titles[i],676,y,22,muted);
        bool available=t.samples>0;
        if(!i) {
            available=feeds.active(now,feedNames[4]);
            snprintf(buf,sizeof buf,"%.0f",feeds.latest(feedNames[4]));
        } else if(i==3) {
            snprintf(buf,sizeof buf,"%u",t.samples);
            available=true;
        } else snprintf(buf,sizeof buf,"%.2f",i==1?t.low:t.high);
        out.text(available?buf:"–",1224,y,28,ink,Right,true);
    }
    out.box(676,336,548,1,divider);
    out.text(t.active?"Press or leave this page to stop.":t.used?"Relaunch to repeat the test.":"Stay parked. No calibration is saved.",676,371,18,muted);
}
}

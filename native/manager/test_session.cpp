#include "session.h"
#include <cassert>
using namespace suprapro;

int main() {
    Session s;
    const Reading ok{Diag::kOk,0,true};
    s.update(CHANNELS,0,1,ok);
    s.update(BRAKE,0,1,ok);
    assert(!s.started && !s.row[BRAKE].attempts);

    const Session::Row &afr=s.row[AFR];
    s.update(AFR,0,10,ok);
    assert(s.started && s.start==0 && afr.valid==1 && afr.intervalMs==0);
    s.update(AFR,100,2102,{Diag::kTimeout});
    s.update(AFR,2200,2212,{Diag::kOk,0,false,Issue::OutOfRange});
    s.update(AFR,2300,2300+lifetime(AFR)+1,ok);
    s.update(AFR,3400,3399,ok);
    assert(s.afrOutOfRange==1 && afr.valid==1 && afr.errors==4 && afr.slowestMs==2002);
    s.update(OIL,3500,5000,ok);
    assert(s.row[OIL].valid==1 && s.row[OIL].slowestMs==1500);
    s.update(AFR,5100,5100+lifetime(AFR),ok);
    assert(s.start==0 && afr.attempts==6 && afr.valid==2 && afr.intervalMs==5100);
    s.update(AFR,6200,6210,ok);
    s.update(AFR,6300,6301,{Diag::kBusy});
    assert(afr.intervalMs==1100 && afr.slowestMs==2002);
    assert(afr.attempts==afr.valid+afr.errors);

    s=Session{};
    assert(!s.afrOutOfRange && !s.started && !s.row[OIL].valid && !afr.attempts && !afr.errors);
    s.update(AFR,20,25,{Diag::kTimeout});
    s.update(AFR,35,42,ok);
    assert(s.start==20 && afr.intervalMs==0 && afr.slowestMs==7);
    s.update(AFR,50,uint64_t(UINT_MAX)+100,ok);
    assert(afr.errors==2 && afr.slowestMs==UINT_MAX);
}

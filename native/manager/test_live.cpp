// Exercise the SDK's actual datagram client with a local fake Manager only.
#include "live.h"
#include "nbt/diag_wire.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/socket.h>
using namespace suprapro;

static uint32_t pixels[Width*Height];
static int peer;
static unsigned sequence=0;

static Reading exchange(Diag &diag,unsigned ch,unsigned raw,int length=0,unsigned status=0,
                        bool wrongId=false,bool negative=false) {
    const scalar &r=*instrument(ch);
    uint8_t wire[NBT_DIAG_WIRE_MAX],reply[]={0x62,uint8_t(r.id>>8),uint8_t(r.id),0,0,0};
    if(wrongId) ++reply[2];
    if(negative) { reply[0]=0x7f; reply[1]=0x22; reply[2]=0x31; length=3; }
    if(r.bytes==2) reply[3]=raw>>8;
    reply[2+r.bytes]=raw;
    int n=nbt_diag_reply_encode(0x12,++sequence,status,NBT_DIAG_VIA_HSFZ,reply,
                                status?0:length?length:3+r.bytes,wire,sizeof wire);
    assert(n>0 && send(peer,wire,n,0)==n);
    Reading result=readInstrument(diag,r);
    auto size=recv(peer,wire,sizeof wire,0);
    nbt_diag_request req;
    assert(size==9 && nbt_diag_request_decode(wire,size,&req)==0);
    assert(req.id==sequence && req.ecu==0x12 && req.size==3 && req.uds[0]==0x22);
    assert(256u*req.uds[1]+req.uds[2]==r.id);
    return result;
}

static void capture(const char *path,const View &v) {
    assert(drawLive(pixels,v));
    Canvas canvas(pixels);
    canvas.text("SIMULATED",245,453,20,amber);
    FILE *out=fopen(path,"wb");
    assert(out && fwrite(pixels,sizeof pixels,1,out)==1 && !fclose(out));
}

int main() {
    alarm(10);
    unsetenv("NBT_DIAG_FD");
    Live missing;
    missing.start();
    assert(missing.draw(pixels));
    int ends[2];
    assert(socketpair(AF_UNIX,SOCK_DGRAM,0,ends)==0);
    peer=ends[1];
    if(peer==10) peer=dup(peer);
    assert(dup2(ends[0],10)==10);
    assert(setenv("NBT_DIAG_FD","10",1)==0);
    Diag diag;
    assert(diag.init());
    assert(!instrument(BRAKE) && !instrument(FL_P) && !instrument(CYL1));
    Schedule schedule;
    Telemetry data;
    unsigned raw[CHANNELS]={};
    raw[BOOST]=25600; raw[RPM]=6170; raw[OIL]=192; raw[PRESSURE]=3150;
    raw[COOLANT]=3651; raw[TRANS]=178; raw[INTAKE]=108; raw[AFR]=4096;
    raw[SPEED]=8100; raw[PEDAL]=2200; raw[OUTSIDE]=128;
    for(unsigned i=0;i<InstrumentCount;i++) {
        uint64_t now=1000+i*RequestGap;
        const scalar *r=schedule.next(now);
        assert(r && r->channel==instruments[i]);
        Reading reading=exchange(diag,r->channel,raw[r->channel]);
        assert(reading.valid);
        data.update(r->channel,now,now,reading);
    }
    View full=data.view(1600);
    assert(full.s.value[RPM]==3085 && full.s.value[OIL]==96);
    assert(full.peak.valid && full.peak.psi>14.31 && full.peak.psi<14.32);
    assert(full.s.value[PEDAL]==55 && full.s.value[OUTSIDE]==24);
    capture("live.bgra",full);
    assert(!exchange(diag,RPM,112,4).valid && !exchange(diag,RPM,112,6).valid);
    assert(!exchange(diag,BOOST,25600,0,0,true).valid);
    assert(!exchange(diag,BOOST,25600,0,0,false,true).valid);
    assert(!exchange(diag,RPM,65535).valid && !exchange(diag,TRANS,255).valid);
    assert(!exchange(diag,PEDAL,4001).valid);
    assert(!data.view(999).s.valid);
    data.update(RPM,1700,1701,exchange(diag,RPM,65535));
    assert(!(data.view(1701).s.valid&BIT(RPM)));
    View partial=data.view(2600);
    assert(!partial.peak.valid && !(partial.s.valid&BIT(BOOST)) && partial.s.valid&BIT(OIL));
    capture("live-partial.bgra",partial);
    assert(!data.view(7000).s.valid);
    data.update(BOOST,7000,9000,exchange(diag,BOOST,30000));
    assert(!data.view(9000).peak.valid);
    data.update(BOOST,30500,30501,exchange(diag,BOOST,12800));
    assert(data.view(30999).peak.psi==full.peak.psi && data.view(31000).peak.psi<0);
    data.update(RPM,31000,31000,exchange(diag,RPM,0,0,NBT_DIAG_BUSY));
    assert(!data.view(31000).s.valid);
    // A pending request must not block Back or a Manager stop.
    {
        Live app;
        app.start();
        uint8_t wire[16];
        assert(recv(peer,wire,sizeof wire,0)==9);
        assert(app.draw(pixels));
    }
    puts("Passed offline DME bridge and live renderer tests");
}

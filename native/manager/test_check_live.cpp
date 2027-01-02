// Host-only parked check. Drive the real Live worker through a private SDK
// socketpair. No MOST, CDS files, vehicle, listener or external clock tricks.
#include "live.h"
#include "nbt/diag_wire.h"
#include <cassert>
#include <dirent.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>

using namespace suprapro;
using nbt::app::monotonic_ms;
using std::string;

static uint32_t pixels[Width*Height];

struct Peer {
    int fd;
    unsigned zeros=0;

    Peer() {
        int pair[2];
        assert(!socketpair(AF_UNIX,SOCK_DGRAM,0,pair));
        fd=pair[1]==10?dup(pair[1]):pair[1];
        assert(fd>=0 && dup2(pair[0],10)==10);
        if(pair[0]!=10) close(pair[0]);
        assert(!setenv("NBT_DIAG_FD","10",1));
    }
    ~Peer() { close(fd); close(10); }

    void serve(int timeout) {
        pollfd slot={fd,POLLIN,0};
        int ready=poll(&slot,1,timeout);
        assert(ready>=0);
        if(!ready) return;
        uint8_t wire[NBT_DIAG_WIRE_MAX];
        ssize_t n=recv(fd,wire,sizeof wire,0);
        nbt_diag_request req={};
        assert(n>0 && !nbt_diag_request_decode(wire,size_t(n),&req));
        assert(req.ecu==0x12 && req.size==3 && req.uds[0]==0x22);
        const unsigned did=(unsigned(req.uds[1])<<8)|req.uds[2];
        const scalar *r=nullptr;
        for(const auto &candidate:channels)
            if(candidate.id==did && (instrument(candidate.channel)==&candidate ||
                                     auxiliaryInstrument(candidate.channel)==&candidate)) r=&candidate;
        assert(r && (r->bytes==1 || r->bytes==2 || r->bytes==13));
        unsigned raw[CHANNELS]={};
        raw[BOOST]=12400; raw[RPM]=1620; raw[OIL]=192; raw[PRESSURE]=2080;
        raw[COOLANT]=3651; raw[TRANS]=178; raw[INTAKE]=108; raw[AFR]=4096;
        raw[OUTSIDE]=128; raw[RADIATOR]=164; raw[RADIATOR_FAN_REQUEST]=3750;
        raw[TURBO_PUMP_TARGET]=46; raw[MANIFOLD]=12800; raw[PRE_THROTTLE]=13696;
        raw[RAIL_ACTUAL]=10000; raw[RAIL_TARGET]=10000; raw[FUEL_TEMP]=112;
        if(r->channel==SPEED) ++zeros;
        const unsigned value=raw[r->channel];
        uint8_t reply[16]={0x62,req.uds[1],req.uds[2],uint8_t(value>>8),uint8_t(value)};
        if(r->bytes==1) reply[3]=uint8_t(value);
        if(r->bytes==13) { reply[3+5]=46; reply[3+2]=12; }
        int len=nbt_diag_reply_encode(0x12,req.id,NBT_DIAG_OK,NBT_DIAG_VIA_HSFZ,
                                      reply,3+r->bytes,wire,sizeof wire);
        assert(len>0 && send(fd,wire,len,0)==len);
    }

    // The gateway is responsive between display frames. Keep the display
    // near its normal 50 ms period even when the worker has no request.
    void frame(Live &app) {
        uint64_t now=monotonic_ms(),until=now+50;
        app.foreground(now,false);
        assert(app.draw(pixels));
        while((now=monotonic_ms())<until) serve(int(until-now));
    }
};

static string readReport(const string &path) {
    FILE *file=fopen(path.c_str(),"rb");
    if(!file) { assert(errno==ENOENT); return {}; }
    char buffer[65537];
    size_t n=fread(buffer,1,sizeof buffer,file);
    assert(n && n<sizeof buffer && !ferror(file) && !fclose(file));
    string report(buffer,n);
    assert(report.find("suprapro-health\t1\n")==0 && report.compare(n-4,4,"end\n")==0);
    return report;
}

static unsigned metric(const string &report,const string &name) {
    const string key="\nmetric\tcheck."+name+"\t";
    size_t start=report.find(key);
    assert(start!=string::npos && report.find(key,start+1)==string::npos);
    char *end=nullptr;
    unsigned long number=strtoul(report.c_str()+start+key.size(),&end,10);
    assert(end>report.c_str()+start+key.size() && *end=='\n' && number<=UINT_MAX);
    return unsigned(number);
}

static string awaitReport(Live &app,Peer &peer,const string &path,unsigned run,ParkedCheck::Result result) {
    const auto deadline=monotonic_ms()+(result==ParkedCheck::Complete?66000:4000);
    do {
        peer.frame(app);
        const string report=readReport(path);
        if(report.empty() || metric(report,"run")!=run) continue;
        unsigned actual=metric(report,"result");
        if(actual==result) return report;
        assert(actual==ParkedCheck::Running);
    } while(monotonic_ms()<deadline);
    fprintf(stderr,"Timed out waiting for check %u, result %u\n",run,unsigned(result));
    abort();
}

static void selectCheck(Live &app) {
    app.press();
    app.turn(-1); // Last action on Daily.
    app.press();
}

static void beginCheck(Live &app,Peer &peer,const string &file,unsigned run) {
    selectCheck(app);
    awaitReport(app,peer,file,run,ParkedCheck::Running);
    app.layout(1);
    app.turn(1);
    peer.frame(app);
}

static void verifyComplete(const string &report) {
    assert(metric(report,"duration_ms")>=60000);
    const char *names[]={"daily","sport","track","cooling","fuel","tyres"};
    for(unsigned i=0;i<ParkedCheck::Count;++i) {
        string prefix=string(names[i])+".";
        assert(metric(report,prefix+"ms")>=ParkedCheck::length(i));
        assert(metric(report,prefix+"frames")>0 && metric(report,prefix+"max_frame_ms")<=500);
        assert(metric(report,prefix+"engine_frames")>0);
        assert(metric(report,prefix+"gateway")>0 && metric(report,prefix+"valid")>0);
        assert(!metric(report,prefix+"most") && !metric(report,prefix+"tyre_frames"));
        // This fixture supplies only the Manager engine channel. Never
        // fabricate wheel readings to make the Tyres page look complete.
        assert(bool(metric(report,prefix+"complete_frames"))==(i!=5));
    }
}

int main(int argc,char **argv) {
    assert(argc==1 || argc==2);
    const bool full=argc==2;
    alarm(full?85:25);
    char temp[]="/tmp/suprapro-check-XXXXXX";
    const char *root=full?argv[1]:mkdtemp(temp);
    assert(root && *root=='/' && strlen(root)<480);
    struct stat st;
    assert(!lstat(root,&st) && S_ISDIR(st.st_mode));
    DIR *dir=opendir(root);
    assert(dir);
    while(auto entry=readdir(dir))
        assert(!strcmp(entry->d_name,".") || !strcmp(entry->d_name,".."));
    assert(!closedir(dir));
    assert(!setenv("NBT_DATA_DIR",root,1));
    for(auto key:{"NBT_MOST_FD","NBT_CDS_DIR","NBT_SETTING_TRANSPORT","NBT_SETTING_REPORTS",
                  "NBT_SETTING_REQUESTS","NBT_SETTING_FIRST","NBT_SETTING_DIAGNOSTICS"}) unsetenv(key);
    const string base=string(root)+"/suprapro-",file=base+"check.tsv";
    string finalReport;
    {
        Peer peer;
        volatile sig_atomic_t resume=0;
        Live app;
        app.guard(&resume);
        app.start();
        if(!full) {
            selectCheck(app); // No speed replies have been supplied yet.
            const string refused=awaitReport(app,peer,file,1,ParkedCheck::NoStationary);
            assert(!metric(refused,"daily.frames") && !metric(refused,"daily.attempts"));
            peer.frame(app);
            app.press();
        }
        const uint64_t deadline=monotonic_ms()+8000;
        while(peer.zeros<2 && monotonic_ms()<deadline) peer.frame(app);
        assert(peer.zeros>=2);
        peer.frame(app);
        beginCheck(app,peer,file,full?1:2);
        if(full) {
            finalReport=awaitReport(app,peer,file,1,ParkedCheck::Complete);
            verifyComplete(finalReport);
        } else {
            app.press(); // Cancel without exiting.
            const string cancelled=awaitReport(app,peer,file,2,ParkedCheck::Cancelled);
            assert(metric(cancelled,"test_tilts") && metric(cancelled,"test_turns"));
            peer.frame(app);
            app.press(); // Dismiss the result.
            beginCheck(app,peer,file,3);
            __atomic_store_n(&resume,1,__ATOMIC_RELAXED);
            finalReport=awaitReport(app,peer,file,3,ParkedCheck::Interrupted);
            assert(!__atomic_load_n(&resume,__ATOMIC_RELAXED));
        }
        assert(metric(finalReport,"test_tilts") && metric(finalReport,"test_turns"));
    }
    assert(!lstat(file.c_str(),&st) && S_ISREG(st.st_mode) && (st.st_mode&0777)==0600);
    assert(readReport(file)==finalReport);
    assert(access((base+"stage.tsv").c_str(),F_OK) && errno==ENOENT);
    if(!full) {
        assert(!unlink(file.c_str()));
        assert(!unlink((base+"health.tsv").c_str()));
        assert(!rmdir(root));
    }
    alarm(0);
    puts(full?"Passed 60-second synthetic parked check and persisted report":
              "Passed parked check missing speed, cancellation, resume interruption and persistence");
}

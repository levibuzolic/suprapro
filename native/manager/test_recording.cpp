// No vehicle, network, removable media or real recordings.
#include <sys/statvfs.h>
#include <unistd.h>
// Inject failures only in this translation unit. Leave primitive I/O intact.
static bool denySpace=false,failSync=false;
static int testSpace(const char *root,struct statvfs *out) {
    int rc=statvfs(root,out);
    if(!rc && denySpace) out->f_bavail=0;
    return rc;
}
static int testSync(int fd) { return failSync?-1:fsync(fd); }
#define statvfs(root,out) testSpace(root,out)
#define fsync(fd) testSync(fd)
#include "recording.h"
#undef fsync
#undef statvfs
#include <cassert>
#include <string>

using namespace suprapro;
using std::string;

static void waitFor(Recorder &rec,Recorder::State expected) {
    for(unsigned i=0;i<5000 && rec.state()!=expected;++i) usleep(1000);
    assert(rec.state()==expected);
}

static void sample(Recorder &rec,const char *dir) {
    assert(rec.start(dir,100,true));
    waitFor(rec,Recorder::Active);
    assert(!rec.start(dir,100,true));
    Feeds feeds;
    Tyres tyres;
    snapshot s={};
    s.time=102;
    feeds.observe(102,1,feedNames[1],R"({"RPMSpeed":1900})");
    rec.frame(s,feeds,tyres,0); // Baseline and duplicate cannot appear.
    rec.frame(s,feeds,tyres,0);
    const Reading rpm(Diag::kOk,2300,true),pressure(Diag::kOk,53,true);
    rec.engine(RPM,98,112,rpm,Diag::kViaMost,false,false); // Pre-session.
    rec.engine(BOOST,112,122,Reading(Diag::kOk,8,true),Diag::kViaMost,false,false,true,&rpm,&pressure);
    rec.engine(AFR,130,153,Reading(Diag::kOk,0,false,Issue::OutOfRange),Diag::kViaGateway,true,false);
    rec.engine(TURBO_PUMP_ACTUAL,160,170,Reading(Diag::kOk,6,true),Diag::kViaGateway,true,true);
    rec.engine(SPEED,171,198,Reading(Diag::kOk,50,true),Diag::kViaGateway,true,false);
    s.time=200;
    feeds.observe(200,2,feedNames[1],R"({"RPMSpeed":1900})");
    const uint8_t units[12]={0,0,0,1,0,0,0,3},status[5]={0,0,0xa0,0,0};
    const uint8_t psi[]={1,84,1,85,1,86,1,87};
    tyres.observe(194,Tyres::Units,units,sizeof units);
    tyres.observe(195,Tyres::Status,status,sizeof status);
    tyres.observe(196,Tyres::Pressure,psi,sizeof psi);
    tyres.apply(s);
    rec.frame(s,feeds,tyres,BIT(RPM));
    rec.frame(s,feeds,tyres,BIT(RPM));
    // Live::press may consume speed just before draw. The next frame reads
    // the same sequence. Preserve the original time and log it exactly once.
    feeds.observe(220,4,feedNames[2],R"({"speedActual":84})");
    s.time=221;
    feeds.observe(s.time,4,feedNames[2],R"({"speedActual":84})");
    rec.frame(s,feeds,tyres,BIT(SPEED));
    s.time=222;
    rec.frame(s,feeds,tyres,BIT(SPEED));
    rec.tick(250);
    assert(rec.mark(250));
    assert(rec.markers()==1 && rec.drops()==0);
    rec.stop(275);
    assert(!rec.mark(280));
    waitFor(rec,Recorder::Saved);
    assert(rec.slot()==1 && rec.elapsed(300)==175);
}

int main(int argc,char **argv) {
    Recorder rec;
    assert(rec.state()==Recorder::Off && !rec.mark(0));
    char tmp[]="/tmp/suprapro-test-XXXXXX";
    char *dir=mkdtemp(tmp);
    assert(dir);
    const string prefix=string(dir)+"/suprapro-";
    auto file=[&](int slot) { return prefix+std::to_string(slot)+".spr"; };
    assert(!rec.start(dir,0,false));
    assert(!rec.start(".",0,true));
    assert(!rec.start(nullptr,0,true));
    assert(!rec.start((string(dir)+"/..").c_str(),0,true));
    assert(rec.start((string(dir)+"/missing").c_str(),0,true));
    waitFor(rec,Recorder::Failed);
    assert(!chmod(dir,0755));
    assert(rec.start(dir,0,true));
    waitFor(rec,Recorder::Failed);
    assert(!chmod(dir,0700));
    denySpace=true;
    assert(rec.start(dir,0,true));
    waitFor(rec,Recorder::Full);
    assert(rec.slot()==0);
    denySpace=false;
    volatile sig_atomic_t resume=0;
    rec.guard(&resume);
    sample(rec,dir);
    if(argc==2) { // Optional cross-language test using a fresh private directory.
        const string path=string(argv[1])+"/suprapro-1.spr";
        int src=open(file(1).c_str(),O_RDONLY);
        int dest=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);
        char bytes[4096];
        ssize_t n=read(src,bytes,sizeof bytes);
        assert(n>0 && n<ssize_t(sizeof bytes) && write(dest,bytes,n)==n);
        assert(!close(src) && !close(dest));
    }
    assert(rec.start(dir,300,true));
    waitFor(rec,Recorder::Active);
    assert(rec.mark(320));
    __atomic_store_n(&resume,1,__ATOMIC_RELAXED);
    assert(!rec.mark(350));
    waitFor(rec,Recorder::Interrupted);
    assert(rec.slot()==2 && !rec.start(dir,355,true));
    __atomic_store_n(&resume,0,__ATOMIC_RELAXED);
    assert(rec.start(dir,400,true));
    waitFor(rec,Recorder::Active);
    rec.tick(901);
    waitFor(rec,Recorder::Interrupted);
    assert(rec.slot()==0 && access(file(3).c_str(),F_OK)!=0);
    assert(rec.start(dir,1000,true));
    waitFor(rec,Recorder::Active);
    for(unsigned i=0;i<30000;++i) rec.mark(1010);
    rec.stop(1011);
    waitFor(rec,Recorder::Saved);
    assert(rec.markers()+rec.drops()==30000 && rec.drops()>0);
    failSync=true;
    assert(rec.start(dir,1200,true));
    waitFor(rec,Recorder::Active);
    assert(rec.mark(1210));
    rec.stop(1220);
    waitFor(rec,Recorder::Failed);
    assert(rec.slot()==0 && access(file(4).c_str(),F_OK)!=0);
    assert(!unlink((prefix+"4.part").c_str()));
    failSync=false;
    for(int i=1;i<=3;++i) assert(!unlink(file(i).c_str()));
    const string partial=prefix+"1.part";
    int fd=open(partial.c_str(),O_CREAT|O_WRONLY|O_EXCL,0600);
    assert(fd>=0 && !ftruncate(fd,16*1024*1024-80) && !close(fd));
    assert(rec.start(dir,2000,true));
    waitFor(rec,Recorder::Active);
    assert(rec.mark(2001) && !rec.mark(2002));
    waitFor(rec,Recorder::Full);
    assert(rec.slot()==2 && !unlink(file(2).c_str()) && !unlink(partial.c_str()));
    assert(!symlink("unrelated",file(1).c_str()));
    assert(rec.start(dir,3000,true));
    waitFor(rec,Recorder::Failed);
    assert(!unlink(file(1).c_str()));
    for(int i=1;i<=8;++i) {
        fd=open(file(i).c_str(),O_CREAT|O_WRONLY|O_EXCL,0600);
        assert(fd>=0 && !close(fd));
    }
    assert(rec.start(dir,4000,true));
    waitFor(rec,Recorder::Full);
    for(int i=1;i<=8;++i) assert(!unlink(file(i).c_str()));
    assert(!rmdir(dir));
}

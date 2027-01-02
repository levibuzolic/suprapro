#pragma once
#include "telemetry.h"
#include "feeds.h"
#include "tyres.h"
#include <errno.h>
#include <fcntl.h>
#include <initializer_list>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace suprapro {

// Producers submit observations only. This writer never asks the car for data.
// One instance on the foreground Live screen. Guard and start are UI calls.
// All file operations run off the UI and diagnostic threads.
class Recorder {
public:
    enum State { Off, Starting, Active, Saving, Saved, Interrupted, Full, Failed };
    Recorder()=default;
    Recorder(const Recorder &)=delete;
    Recorder &operator=(const Recorder &)=delete;
    ~Recorder() {
        { Lock lock(mu); finish(last,Interrupted); }
        if(joinable) pthread_join(thread,nullptr);
        free(queue);
        pthread_mutex_destroy(&mu);
    }
    // Set before launch. The caller latches SIGCONT until interrupt() has run.
    void guard(volatile sig_atomic_t *flag) { resumed=flag; }

    bool start(const char *dir,uint64_t now,bool foregroundSafe) {
        Lock lock(mu);
        if(phase==Active || phase==Starting || phase==Saving) return false;
        // A terminal phase is published after all I/O and as the last locked
        // operation of the thread. Only a terminated writer can be reaped here.
        if(joinable) { pthread_join(thread,nullptr); joinable=false; }
        phase=Failed;
        slotId=lost=marks=attempts=counter=count=head=budget=0;
        started=last=ended=now;
        first=true;
        reason=Saved;
        if(!foregroundSafe || paused() || !dir || *dir!='/' || !dir[1] ||
           strlen(dir)>=sizeof root || strstr(dir,"/../") || strstr(dir,"/./") ||
           strstr(dir,"//") || !strcmp(strrchr(dir,'/'),"/..") ||
           !strcmp(strrchr(dir,'/'),"/.")) return false;
        strcpy(root,dir);
        if(!queue) queue=static_cast<Row *>(malloc(sizeof(Row)*Capacity));
        if(!queue) return false;
        phase=Starting;
        if(pthread_create(&thread,nullptr,run,this)) { phase=Failed; return false; }
        joinable=true;
        return true;
    }
    void stop(uint64_t now) { Lock lock(mu); finish(now,paused()?Interrupted:Saved); }
    void interrupt(uint64_t now) { Lock lock(mu); finish(now,Interrupted); }
    void tick(uint64_t now) {
        Lock lock(mu);
        if(phase!=Starting && phase!=Active) return;
        if(paused() || now<last || now-last>500 || now-started>=MaxMs) finish(last,Interrupted);
        else last=now;
    }
    State state() const { Lock lock(mu); return phase; }
    unsigned slot() const { Lock lock(mu); return slotId; }
    unsigned markers() const { Lock lock(mu); return marks; }
    unsigned drops() const { Lock lock(mu); return lost; }
    unsigned elapsed(uint64_t now) const {
        Lock lock(mu);
        const uint64_t end=phase==Starting || phase==Active?now:ended;
        return end>=started && end-started<=MaxMs?unsigned(end-started):0;
    }
    const char *label() const {
        Lock lock(mu);
        switch(phase) {
        case Off:return "REC OFF";
        case Starting:return "STARTING";
        case Active:return lost?"REC GAPS":"REC";
        case Saving:return "SAVING";
        case Saved:return lost?"SAVED GAPS":"SAVED";
        case Interrupted:return "INTERRUPTED";
        case Full:return "STORAGE FULL";
        default:return "REC FAILED";
        }
    }
    bool mark(uint64_t now) {
        Lock lock(mu);
        if(!admit(now) || !room(1)) return false;
        ++marks;
        ++counter;
        add(36,8,now,now,marks,true);
        return true;
    }

    // Call at completion, including a failed grouped attempt. Reject in-flight
    // requests from before activation, even at an ambiguous same-ms boundary.
    void engine(unsigned ch,uint64_t sent,uint64_t received,const Reading &r,Diag::Via route,
                bool managed,bool probe,bool grouped=false,const Reading *rpm=nullptr,
                const Reading *oilPressure=nullptr) {
        Lock lock(mu);
        if(!admit(received) || sent<=started || sent>received) return;
        unsigned id=signalId(ch);
        if(!id || (grouped && ch!=BOOST)) return;
        unsigned source=route==Diag::kViaGateway?1:route==Diag::kViaMost?(managed?2:3):(managed?4:5);
        bool triplet=grouped && r.valid && rpm && rpm->valid && oilPressure && oilPressure->valid;
        bool pump=ch==TURBO_PUMP_ACTUAL && r.valid;
        if(!room(triplet?3:pump?2:1)) return;
        ++counter;
        unsigned flags=(probe?2u:0u)|(grouped?4u:0u);
        if(grouped && !triplet) {
            add(35,source,sent,received,0,false,flags,r.status,r.issue,r.negativeCode);
            return;
        }
        add(id,source,sent,received,ch==SPEED?r.value*1.609344:r.value,r.valid,
            flags,r.status,r.issue,r.negativeCode);
        if(triplet) {
            add(2,source,sent,received,rpm->value,true,flags);
            add(6,source,sent,received,oilPressure->value,true,flags);
        }
        if(pump) add(15,source,sent,received,r.secondary,r.secondaryValid,flags);
    }

    // Counts are per property/report, not frames. Baseline on activation.
    // History overwritten between UI observations cannot be reconstructed.
    void frame(const snapshot &s,const Feeds &feeds,const Tyres &tyres,uint64_t fromCds) {
        Lock lock(mu);
        if(!admit(s.time)) return;
        static const unsigned ids[]={3,2,5,22,24,25,26};
        static_assert(sizeof ids/sizeof *ids==sizeof feedNames/sizeof *feedNames,"Check CDS inputs");
        for(unsigned i=0;i<7;++i) {
            const char *name=feedNames[i];
            unsigned n=feeds.samples(name);
            bool changed=!first && n>feedCount[i];
            feedCount[i]=n;
            if(!changed || !feeds.active(s.time,name)) continue;
            unsigned age=feeds.age(s.time,name);
            if(age>=s.time-started) continue;
            uint64_t at=s.time-age;
            if(i==3) {
                double x=0,y=0;
                if(feeds.lateral(s.time,x) && feeds.longitudinal(s.time,y) && room(2)) {
                    ++counter;
                    add(22,6,at,at,x,true);
                    add(23,6,at,at,y,true);
                }
            } else if(room(1)) {
                ++counter;
                uint64_t bit=i==0?BIT(PEDAL):i==1?BIT(RPM):i==2?BIT(SPEED):0;
                add(ids[i],6,at,at,feeds.latest(name),true,(bit&fromCds)?8:0);
            }
        }
        for(unsigned i=0;i<2;++i) {
            unsigned report=i?Tyres::Temperature:Tyres::Pressure;
            unsigned n=tyres.count(report);
            bool changed=!first && n>wheelCount[i];
            wheelCount[i]=n;
            uint64_t age=tyres.age(s.time,report);
            if(!changed || age>=s.time-started || !room(4)) continue;
            ++counter;
            for(unsigned k=0;k<4;++k) {
                unsigned ch=FL_P+2*k+i;
                bool valid=(s.valid&BIT(ch))!=0;
                add(27+i*4+k,7,s.time-age,s.time,valid?s.value[ch]:0,valid);
            }
        }
        first=false;
    }

private:
    enum { Capacity=1024, Quota=16*1024*1024, Reserve=128*1024*1024, MaxMs=86400000 };
    struct Lock {
        pthread_mutex_t &mutex;
        explicit Lock(pthread_mutex_t &m):mutex(m) { pthread_mutex_lock(&mutex); }
        ~Lock() { pthread_mutex_unlock(&mutex); }
    };
    mutable pthread_mutex_t mu=PTHREAD_MUTEX_INITIALIZER;
    volatile sig_atomic_t *resumed=nullptr;
    pthread_t thread={};
    bool joinable=false,first=true;
    State phase=Off,reason=Saved;
    char root[448]={};
    uint64_t started=0,last=0,ended=0;
    unsigned slotId=0,lost=0,marks=0,attempts=0,counter=0,count=0,head=0,budget=0;
    unsigned feedCount[7]={},wheelCount[2]={};
    struct Row { unsigned char bytes[32]; };
    Row *queue=nullptr;

    static unsigned signalId(unsigned ch) {
        static const unsigned channels[]={BOOST,RPM,PEDAL,AFR,SPEED,PRESSURE,OIL,COOLANT,TRANS,
            INTAKE,OUTSIDE,RADIATOR,RADIATOR_FAN_REQUEST,TURBO_PUMP_ACTUAL,TURBO_PUMP_CURRENT,
            TURBO_PUMP_TARGET,MANIFOLD,RAIL_ACTUAL,RAIL_TARGET,PRE_THROTTLE,FUEL_TEMP};
        for(unsigned i=0;i<sizeof channels/sizeof *channels;++i) if(ch==channels[i]) return i+1;
        return 0;
    }
    bool paused() const { return resumed && __atomic_load_n(resumed,__ATOMIC_RELAXED); }
    void finish(uint64_t now,State why) {
        if(phase!=Starting && phase!=Active) return;
        if(now<last || now-last>500 || now-started>MaxMs) { why=Interrupted; now=last; }
        if(now>ended) ended=now;
        reason=why;
        phase=Saving;
    }
    bool admit(uint64_t now) {
        if(phase!=Active || now<started) return false;
        if(paused() || (now>last && now-last>500) || now-started>=MaxMs) {
            finish(last,Interrupted);
            return false;
        }
        if(now>ended) ended=now;
        return true;
    }
    bool room(unsigned n) {
        if(phase!=Active) return false;
        if(budget<n) { finish(ended,Full); return false; }
        if(count+n>Capacity) { lost+=n; attempts+=n; return false; }
        budget-=n;
        return true;
    }
    static void put(unsigned char *out,uint64_t v,unsigned n=4) {
        for(unsigned j=0;j<n;++j) { out[j]=v&255u; v>>=8; }
    }
    void add(unsigned id,unsigned source,uint64_t sent,uint64_t observed,double value,bool valid,
             unsigned flags=0,unsigned status=0,Issue issue=Issue::None,int negative=-1) {
        unsigned char *p=queue[(head+count++)%Capacity].bytes;
        put(p,sent-started); put(p+4,observed-started);
        put(p+8,++attempts); put(p+12,counter);
        static_assert(sizeof(double)==8,"SPR1 requires binary64");
        uint64_t bits=0;
        if(valid) memcpy(&bits,&value,8);
        put(p+16,bits,8);
        p[24]=id; p[25]=source; p[26]=flags|(valid?1u:0u);
        p[27]=status; p[28]=unsigned(issue); p[29]=negative<0?255:negative;
        p[30]=p[31]=0;
    }

    static State storage(const char *dir) {
        struct statvfs fs;
        if(statvfs(dir,&fs) || (fs.f_flag&ST_RDONLY)) return Failed;
        unsigned unit=fs.f_frsize?fs.f_frsize:fs.f_bsize;
        if(!unit) return Failed;
        return uint64_t(fs.f_bavail)*unit>=Reserve+65536u?Active:Full;
    }
    static bool absent(const char *path) {
        struct stat st;
        return lstat(path,&st)!=0 && errno==ENOENT;
    }
    State prepare(char *part,char *final,unsigned &rows,unsigned &slot) {
        struct stat st;
        if(lstat(root,&st) || !S_ISDIR(st.st_mode) || st.st_uid!=geteuid() ||
           (st.st_mode&0777)!=0700) return Failed;
        unsigned available=Quota;
        for(unsigned i=1;i<=8;++i) {
            bool used=false;
            for(const char *ext:{"part","spr"}) {
                char path[512];
                snprintf(path,sizeof path,"%s/suprapro-%u.%s",root,i,ext);
                if(lstat(path,&st)) {
                    if(errno!=ENOENT) return Failed;
                } else {
                    if(!S_ISREG(st.st_mode) || st.st_nlink!=1 || st.st_size<0) return Failed;
                    if(uint64_t(st.st_size)>=available) return Full;
                    available-=unsigned(st.st_size);
                    used=true;
                }
            }
            if(!used && !slot) slot=i;
        }
        if(!slot || available<80) return Full;
        State status=storage(root);
        if(status!=Active) return status;
        snprintf(part,512,"%s/suprapro-%u.part",root,slot);
        snprintf(final,512,"%s/suprapro-%u.spr",root,slot);
        rows=(available-48)/sizeof(Row);
        return Active;
    }
    static bool append(int fd,const unsigned char *p,size_t n,unsigned &crc) {
        for(size_t i=0;i<n;++i) {
            crc^=p[i];
            for(int j=0;j<8;++j) crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);
        }
        while(n) {
            ssize_t k=write(fd,p,n);
            if(k<0 && errno==EINTR) continue;
            if(k<=0) return false;
            p+=k; n-=size_t(k);
        }
        return true;
    }
    State store() {
        char part[512],final[512];
        unsigned rows=0,slot=0;
        State ready=prepare(part,final,rows,slot);
        if(ready!=Active) return ready;
        int fd=open(part,O_WRONLY|O_CREAT|O_EXCL,0600);
        if(fd<0) return Failed;
        unsigned crc=~0u,total=0;
        unsigned char header[16]={'S','P','R','1',1,32};
        bool ok=append(fd,header,sizeof header,crc);
        {
            Lock lock(mu);
            if(phase==Starting && ok) {
                budget=rows;
                if(paused()) finish(last,Interrupted);
                else phase=Active;
            }
        }
        uint64_t flush=started,synced=started;
        State result=Failed;
        while(ok) {
            Row batch[128];
            unsigned n=0;
            uint64_t now;
            {
                Lock lock(mu);
                if(paused()) finish(last,Interrupted);
                now=last;
                if(phase==Saving && !count) { result=reason; break; }
                if(phase==Saving || count>=128 || now-flush>=1000) {
                    while(count && n<128) {
                        batch[n++]=queue[head];
                        head=(head+1)%Capacity;
                        --count;
                    }
                    flush=now;
                }
            }
            if(n) {
                ok=storage(root)==Active && append(fd,reinterpret_cast<const unsigned char *>(&batch),n*sizeof(Row),crc);
                total+=n;
            }
            if(ok && now-synced>=5000) { ok=!fsync(fd); synced=now; }
            if(!n) usleep(25000);
        }
        if(ok && total) {
            unsigned char footer[32]={'E','N','D','1'};
            put(footer+4,total); put(footer+8,lost); put(footer+12,ended-started);
            put(footer+16,marks); put(footer+20,result==Interrupted?1:result==Full?2:0);
            ok=append(fd,footer,28,crc);
            put(footer+28,~crc);
            ok=ok && append(fd,footer+28,4,crc) && !fsync(fd);
        }
        if(close(fd)) ok=false;
        if(!ok) return Failed; // The private .part is never a completed file.
        if(!total) {
            if(unlink(part)) return Failed;
            return result==Saved?Off:result;
        }
        if(!absent(final) || rename(part,final)) return Failed;
        { Lock lock(mu); slotId=slot; }
        return result;
    }
    static void *run(void *ctx) {
        Recorder &self=*static_cast<Recorder *>(ctx);
        State result=self.store();
        Lock lock(self.mu);
        self.phase=result;
        return nullptr;
    }
};
}

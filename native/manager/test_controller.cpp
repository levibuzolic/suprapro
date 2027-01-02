// Synthetic E5 controller reports through Manager's decoder, the SDK reader
// and our page navigation. Only a local datagram socket pair is involved.
#include "nbt/controller/input.hpp"
#include "live_options.h"
#include "controller_resume.h"
#include "nbt/most/controller_feed.hpp"
#include <cassert>
#include <cstdio>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {
using namespace suprapro;
constexpr int centre=0x8000;
constexpr unsigned right=4,left=10; // E5.03 C46 uses a twelve-position clock.

struct Dashboard {
    nbt::most::ControllerFeed feed;
    nbt::controller::Input input;
    Navigation nav{OverviewPage};
    int sockets[2];
    unsigned events=0;

    static void dispatch(void *context,const nbt_controller_wire_state &,const nbt::controller::Event &e) {
        auto &dashboard=*static_cast<Dashboard *>(context);
        ++dashboard.events;
        dashboard.nav.turn(e.rotation);
    }

    void poll() { input.poll(sockets[1],dispatch,this); }

    void knob(unsigned position,unsigned tilt=0,bool push=false) {
        const uint8_t bytes[]={0x4c,uint8_t(position>>8),uint8_t(position),uint8_t(push),uint8_t(tilt),0,0,0xff};
        nbt_most_message message={};
        message.fblock=0xe5;
        message.inst=3;
        message.fkt=0xc46;
        message.op=0x0c;
        message.data=bytes;
        message.length=sizeof bytes;
        feed.message(message);
        poll();
    }

    explicit Dashboard(bool baseline=false) {
        assert(socketpair(AF_UNIX,SOCK_DGRAM,0,sockets)==0);
        for(int fd:sockets) assert(fcntl(fd,F_SETFL,O_NONBLOCK)!=-1);
        feed.start(sockets[0],nullptr);
        feed.link(true);
        if(baseline) knob(centre);
        feed.show(true);
        poll();
        assert(input.state().connected && !events && nav.page==OverviewPage);
    }

    ~Dashboard() {
        for(int fd:sockets) close(fd);
    }
};

void launch(int direction) {
    const LivePage adjacent=direction>0?SprintPage:SessionPage;
    Dashboard cold;
    const auto sequence=cold.feed.state().sequence;
    cold.knob(centre+direction);
    // The first absolute position produces no datagram, even with an
    // already armed SDK reader. The application cannot infer a direction.
    assert(cold.feed.state().sequence==sequence && !cold.events && cold.nav.page==OverviewPage);
    cold.knob(centre+2*direction);
    assert(cold.events==1 && cold.nav.page==adjacent);

    Dashboard warm(true);
    warm.knob(centre+direction);
    assert(warm.events==1 && warm.nav.page==adjacent);

    Dashboard fallback;
    unsigned tilt=direction>0?right:left;
    fallback.knob(centre,tilt);
    assert(fallback.events==1 && fallback.nav.page==OverviewPage);
    fallback.knob(centre,tilt);
    fallback.knob(centre);
    assert(fallback.events==2 && fallback.nav.page==OverviewPage); // release only
    fallback.knob(centre-direction);
    assert(fallback.events==3 && fallback.nav.page==(direction>0?SessionPage:SprintPage));
}
}

int main() {
    Dashboard resumed(true);
    for(int i=0;i<3;++i) assert(send(resumed.sockets[0],"x",1,0)==1);
    assert(drainingController(resumed.sockets[1],resumed.input,2));
    assert(!drainingController(resumed.sockets[1],resumed.input,2));
    resumed.knob(centre+4,0,true);
    resumed.knob(centre+4);
    assert(!resumed.events);
    resumed.knob(centre+5);
    assert(resumed.events==1 && resumed.nav.page==SprintPage);
    launch(1);
    launch(-1);
    Dashboard mixed(true);
    mixed.knob(centre+2,left);
    assert(mixed.nav.page==GripPage); // rotation takes priority over a simultaneous tilt
    mixed.knob(centre+2);
    mixed.knob(centre+2,right,true);
    assert(mixed.nav.page==GripPage); // pressing the knob does not also turn the page
    puts("Manager 0.43: first turn needs a baseline. Tilt alone leaves pages unchanged.");
}

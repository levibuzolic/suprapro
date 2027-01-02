// Synthetic E5 controller reports through Manager's decoder, the SDK reader
// and our page navigation. Only a local datagram socket pair is involved.
#include "nbt/controller/input.hpp"
#include "live_options.h"
#include "controller_resume.h"
#include "controller_layout.h"
#include "nbt/most/controller_feed.hpp"
#include <cassert>
#include <cstdio>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {
using namespace suprapro;
constexpr int centre=0x8000;
constexpr unsigned up=1,right=4,down=7,left=10; // E5.03 C46 uses a twelve-position clock.

struct Dashboard {
    nbt::most::ControllerFeed feed;
    nbt::controller::Input input;
    Navigation nav{OverviewPage};
    int sockets[2];
    unsigned events=0,presses=0,layouts=0;
    int direction=0;

    void turn(int steps) { nav.turn(steps); }
    void press() { ++presses; }
    void layout(int steps) {
        ++layouts;
        direction=steps;
        nav.layout(steps);
    }

    static void dispatch(void *context,const nbt_controller_wire_state &state,const nbt::controller::Event &e) {
        auto &dashboard=*static_cast<Dashboard *>(context);
        ++dashboard.events;
        liveControllerInput(dashboard,state,e);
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

void layouts() {
    const LivePage pages[]={DailyPage,SportPage,TrackPage};
    for(auto page:pages) {
        Dashboard d(true);
        d.nav.select(page);
        assert(!d.nav.tiles());
        d.knob(centre,up);
        assert(d.layouts==1 && d.direction==-1 && d.nav.tiles());
        d.knob(centre,up);
        d.knob(centre);
        assert(d.layouts==1 && d.nav.tiles());
        d.knob(centre,down);
        assert(d.layouts==2 && d.direction==1 && !d.nav.tiles());
        d.knob(centre);
        d.knob(centre,down);
        assert(d.layouts==3 && d.direction==1 && d.nav.tiles());
        assert(d.nav.page==page && !d.presses);
    }

    Dashboard d(true);
    d.nav.select(DailyPage);
    const unsigned diagonals[]={2,5,8,11};
    for(auto angle:diagonals) {
        d.knob(centre,angle);
        d.knob(centre);
    }
    d.knob(centre,right);
    d.knob(centre,2); // Up is the only new edge while Right stays held.
    d.knob(centre,up);
    d.knob(centre,down); // Direction changed without passing through neutral.
    d.knob(centre);
    d.knob(centre,down,true);
    d.knob(centre);
    d.knob(centre+1,up,true);
    assert(!d.layouts && !d.presses && d.nav.page==SportPage);
    d.knob(centre+1);
    d.knob(centre+1,0,true);
    d.knob(centre+1,up,true);
    d.knob(centre+1);
    assert(!d.layouts && d.presses==1 && !d.nav.tiles());

    // A tilt already held on return cannot trigger a layout change.
    assert(!drainingController(d.sockets[1],d.input));
    d.knob(centre+1,up);
    d.knob(centre+1);
    assert(!d.layouts);
    d.knob(centre+1,up);
    assert(d.layouts==1 && d.nav.tiles());

    d.knob(centre+1);
    d.nav.open(false);
    d.knob(centre+1,down);
    assert(d.nav.menu && !d.nav.cursor && d.nav.tiles());
    d.knob(centre+1);
    d.nav.select(FeedsPage);
    d.knob(centre+1,up);
    assert(!d.nav.tiles() && d.nav.page==FeedsPage);
    d.knob(centre+1);
    d.nav.select(SportPage);
    assert(d.nav.tiles()); // Per-page choice survived the visit.
    const unsigned before=d.layouts;
    d.knob(centre+2,down);
    assert(d.nav.page==TrackPage && !d.nav.tiles() && d.layouts==before);
}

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
    layouts();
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
    puts("Manager 0.43: first turn needs a baseline. Pure vertical tilts switch layouts once per press.");
}

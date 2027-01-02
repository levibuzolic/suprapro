// The default runner module contains only the demo. Live is a native executable.
#include <unistd.h>
#include "nbt/app/clock.hpp"
#include "nbt/app/lifecycle.hpp"
#include "nbt/app/video.hpp"
#include "nbt/controller/input.hpp"
#include "nbt/ui/gl_presenter.hpp"
#ifdef SUPRAPRO_LIVE
#include "live.h"
#include "controller_resume.h"
#include "controller_layout.h"
#else
#include "demo.h"
#endif

namespace {
using namespace nbt;
using namespace suprapro;
uint32_t pixels[Width*Height];
#ifdef SUPRAPRO_LIVE
volatile sig_atomic_t continued=0;
void onContinue(int) { __atomic_store_n(&continued,1,__ATOMIC_RELAXED); }
#endif
struct Controls {
    bool quit=false;
#ifdef SUPRAPRO_LIVE
    Live screen;
    const char *status="SupraPro";
    void start() {
        struct sigaction resume={};
        sigemptyset(&resume.sa_mask);
        resume.sa_handler=onContinue;
        if(sigaction(SIGCONT,&resume,nullptr)==0) screen.guard(&continued);
        screen.start();
    }
    void advance(uint64_t) {}
    void input(const nbt_controller_wire_state &state,const controller::Event &event) {
        liveControllerInput(screen,state,event);
    }
    bool redraw() const { return true; }
#else
    Demo screen;
    const char *status="SupraPro simulation";
    bool dirty=true;
    uint64_t last=0;
    void start() { last=app::monotonic_ms(); }
    void advance(uint64_t now) {
        if(!screen.paused && now>=last) screen.elapsed+=now-last;
        last=now;
    }
    void input(const nbt_controller_wire_state &,const controller::Event &event) {
        if(event.pressed&NBT_CONTROLLER_PUSH) screen.paused=!screen.paused;
        screen.turn(event.rotation);
        dirty=true;
    }
    bool redraw() {
        bool needed=dirty || !screen.paused;
        dirty=false;
        return needed;
    }
#endif
};

void input(void *ctx,const nbt_controller_wire_state &state,const controller::Event &event) {
    auto &controls=*static_cast<Controls *>(ctx);
    if(controls.quit) return;
#ifdef SUPRAPRO_LIVE
    if(__atomic_load_n(&continued,__ATOMIC_RELAXED)) return;
#endif
    if(event.pressed&NBT_CONTROLLER_BACK) {
#ifdef SUPRAPRO_LIVE
        if(controls.screen.back()) return;
#endif
        controls.quit=true;
        return;
    }
    controls.input(state,event);
}

int run(app::Lifecycle &life) {
    Controls controls;
    if(!controls.screen.draw(pixels)) return 1;
    // The install check needs continuous heartbeats until Manager stops it.
    // No surface or input descriptors are available in this mode.
    if(life.is_check_mode()) {
        if(!life.send_ready()) return 1;
        while(!life.stopping()) {
            bool changed=false;
            life.tick(app::monotonic_ms(),"Checking SupraPro",&changed);
            usleep(100000);
        }
        return 0;
    }
    // Without Manager's show grant a user launch can run invisibly.
    if(!life.is_user_mode() || life.surface_id() <= 0) return 1;
    app::VideoEgl video;
    ui::GlPresenter display;
    if(!video.init(life.surface_id()) || video.window_width()!=Width ||
       video.window_height()!=Height || !display.init(Width,Height)) return 1;
    ui::Frame frame={reinterpret_cast<unsigned char *>(pixels),Width,Height,Width*4};
    auto present=[&]() {
        display.upload(frame);
        display.draw(Width,Height);
        video.swap();
    };
    present();
    if(!life.send_ready()) return 1;
    controller::Input knob;
    // A diagnostics worker may start only here, after user launch and ready.
    controls.start();
#ifdef SUPRAPRO_LIVE
    bool drain=false;
#endif
    while(!life.stopping()) {
        uint64_t now=app::monotonic_ms();
#ifdef SUPRAPRO_LIVE
        if(controls.screen.foreground(now,life.consume_show_requested())) drain=true;
        if(drain) drain=drainingController(life.controller_fd(),knob);
        else
#endif
            knob.poll(life.controller_fd(),input,&controls);
        controls.advance(now);
        if(controls.quit) break;
        if(controls.redraw()) {
            if(!controls.screen.draw(pixels)) return 1;
            present();
        }
        bool changed=false;
        life.tick(now,controls.status,&changed);
        uint64_t end=app::monotonic_ms();
        if(end>=now && end-now<50) usleep((50-(end-now))*1000);
    }
    return 0;
}
}
int main(int argc,char **argv) {
    nbt::app::Lifecycle life;
    int status=life.init(argc,argv);
    if(!status) status=run(life);
    life.close_fds();
    return status;
}

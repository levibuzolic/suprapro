// Standalone NBT Manager display demo. No collector or telemetry permissions.
#include <unistd.h>
#include "nbt/app/clock.hpp"
#include "nbt/app/lifecycle.hpp"
#include "nbt/app/video.hpp"
#include "nbt/controller/input.hpp"
#include "nbt/ui/gl_presenter.hpp"
#include "demo.h"

namespace {
using namespace nbt;
using namespace suprapro;
uint32_t pixels[Width*Height];
struct Controls {
    Demo demo;
    bool quit=false,dirty=true;
};

void input(void *ctx,const nbt_controller_wire_state &,const controller::Event &event) {
    auto &controls=*static_cast<Controls *>(ctx);
    if(event.pressed&NBT_CONTROLLER_BACK) controls.quit=true;
    if(event.pressed&NBT_CONTROLLER_PUSH) controls.demo.paused=!controls.demo.paused;
    controls.demo.turn(event.rotation);
    controls.dirty=true;
}

int run(app::Lifecycle &life) {
    Controls controls;
    if(!controls.demo.draw(pixels)) return 1;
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
    if(!life.is_user_mode()) return 1;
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
    uint64_t last=app::monotonic_ms();
    while(!life.stopping()) {
        uint64_t now=app::monotonic_ms();
        if(!controls.demo.paused && now>=last) controls.demo.elapsed+=now-last;
        last=now;
        knob.poll(life.controller_fd(),input,&controls);
        if(controls.quit) break;
        if(controls.dirty || !controls.demo.paused) {
            if(!controls.demo.draw(pixels)) return 1;
            present();
            controls.dirty=false;
        }
        bool changed=false;
        life.tick(now,"SupraPro simulation",&changed);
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

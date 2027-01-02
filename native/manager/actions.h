#pragma once
#include "source_strip.h"
namespace suprapro {
struct MenuState {
    bool recording=false,stint=false,pit=false,travel=false,confirm=false;
    const char *notice=nullptr;
    const char *name(Action action) const {
        switch(action) {
        case Action::Return:return "Return";
        case Action::Check:return "Parked check  /  60 sec";
        case Action::Layout:return "Change layout";
        case Action::Record:return "Start recording";
        case Action::Stop:return "Stop recording";
        case Action::Mark:return "Mark event";
        case Action::Drive:return "Driving";
        case Action::Diagnose:return "Diagnostics";
        case Action::Review:return "Review";
        case Action::Parked:return "Parked tests";
        case Action::Stint:return stint?"End stint":"Start stint";
        case Action::Pit:return pit?"Close Pit":"Open Pit";
        case Action::Travel:return travel?"Stop test":"Start brake test";
        case Action::Reset:return "Reset session";
        }
        return "";
    }
};

inline bool drawActions(uint32_t *pixels,const Navigation &nav,const MenuState &ui) {
    Canvas out(pixels);
    if(ui.notice) {
        out.box(310,344,660,64,surface,8);
        out.text(ui.notice,640,376,22,amber,Centre);
    } else if(ui.confirm) {
        out.box(270,60,740,310,surface,14);
        out.text("Record this drive?",310,107,30,ink);
        out.text("Saves speed, driver inputs and engine readings locally.",310,170,23,ink);
        out.text("Stop and export before removing the app.",310,205,22,muted);
        out.text("Recording stops on interruption. Gaps may occur.",310,240,22,muted);
        for(int i=0;i<2;i++) {
            int x=310+340*i;
            out.box(x,280,310,56,i==nav.cursor?selectedTab:bg,6);
            if(i==nav.cursor) out.box(x,280,5,56,red);
            out.text(i?"Start recording":"Cancel",x+155,308,24,ink,Centre);
        }
    } else if(nav.menu) {
        const int step=nav.count>9?36:38;
        const int height=54+step*nav.count,top=(426-height)/2;
        out.box(381,top-2,518,height+4,divider,14);
        out.box(383,top,514,height,surface,12);
        out.text("ACTIONS",409,top+26,18,muted);
        out.text(liveNames[nav.page],869,top+26,18,muted,Right);
        for(int i=0;i<nav.count;i++) {
            const int y=top+44+i*step;
            if(nav.cursor==i) {
                out.box(393,y,494,step-1,selectedTab,4);
                out.box(393,y,5,step-1,red);
            }
            if(nav.actions[i]==Action::Layout)
                out.text(nav.tiles()?"Switch to Dials":"Switch to Tiles",863,y+19,17,muted,Right);
            out.text(ui.name(nav.actions[i]),414,y+19,22,nav.cursor==i?ink:muted);
        }
    }
    return !out.missingGlyph;
}
}

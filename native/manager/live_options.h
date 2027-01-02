#pragma once
#include "settings.h"
#include <cstdlib>
#include <cstring>

namespace suprapro {
enum LivePage { OverviewPage, SprintPage, GripPage, ApexPage, OrbitPage, ShiftPage, TracePage, VectorPage, CoolingPage, FuelPage, DrivePage, FeedsPage, SignalsPage, SessionPage, HealthPage, TyresPage, ManualPage, TravelPage, LivePages };
const char *const liveNames[]={"Overview","Sprint","Grip","Apex","Orbit","Shift","Trace","Vector","Cooling","Fuel","Drive","Feeds","Signals","Session","Health","Tyres","Manual","Travel"};
static_assert(sizeof liveNames/sizeof liveNames[0]==LivePages,"Missing Live page");

enum { LiveTabWidth=80, LiveTabLeft=(1280-FeedsPage*LiveTabWidth)/2 };

struct Navigation {
    bool advanced;
    LivePage page, dashboard;
    explicit Navigation(LivePage first,bool all=false):advanced(all),page(first),dashboard(first<FeedsPage?first:OverviewPage) {}
    void turn(int steps) {
        const int start=page<FeedsPage?0:FeedsPage;
        const int count=page<FeedsPage?int(FeedsPage):(advanced?LivePages:ManualPage)-FeedsPage;
        page=LivePage(start+(page-start+steps%count+count)%count);
        if(page<FeedsPage) dashboard=page;
    }
    bool press() {
        if(page==SessionPage) return true;
        page=page<FeedsPage?FeedsPage:dashboard;
        return false;
    }
};

enum class EngineConnection { Most, Fallback, Manager };
constexpr EngineConnection DefaultEngineConnection=EngineConnection::Manager;

struct LiveOptions {
    EngineConnection transport=DefaultEngineConnection;
    sport::Settings units;
    LivePage first=OverviewPage;
    bool overviewTyres=false,advanced=false,grouped=false,gatewayTrial=false,reports=true;

    static bool selected(const char *key,const char *value) {
        const char *setting=std::getenv(key);
        return setting && !std::strcmp(setting,value);
    }
    static sport::Pressure pressureChoice(const char *key) {
        return selected(key,"bar")?sport::Bar:selected(key,"kpa")?sport::KPa:sport::Psi;
    }
    static LiveOptions load() {
        LiveOptions o;
        o.reports=!selected("NBT_SETTING_REPORTS","off");
        o.advanced=selected("NBT_SETTING_DIAGNOSTICS","extended");
        if(selected("NBT_SETTING_TRANSPORT","fallback")) o.transport=EngineConnection::Fallback;
        if(selected("NBT_SETTING_TRANSPORT","most")) o.transport=EngineConnection::Most;
        o.gatewayTrial=o.transport==EngineConnection::Manager && selected("NBT_SETTING_REQUESTS","trial");
        o.grouped=o.gatewayTrial || (o.transport!=EngineConnection::Manager && !selected("NBT_SETTING_REQUESTS","single"));
        if(selected("NBT_SETTING_FIRST","cooling")) o.first=CoolingPage;
        if(selected("NBT_SETTING_FIRST","fuel")) o.first=FuelPage;
        if(selected("NBT_SETTING_TEMPERATURE","fahrenheit")) o.units.temperature=sport::Fahrenheit;
        if(selected("NBT_SETTING_SPEED","mph")) o.units.speed=sport::Mph;
        o.units.boost=pressureChoice("NBT_SETTING_BOOST");
        o.units.tyres=pressureChoice("NBT_SETTING_TYRES");
        o.overviewTyres=selected("NBT_SETTING_OVERVIEW","tyres");
        o.units.oil=pressureChoice("NBT_SETTING_OIL");
        if(selected("NBT_SETTING_BOOST_MAX","20")) o.units.scale.set(20,0);
        if(selected("NBT_SETTING_BOOST_MAX","25")) o.units.scale.set(25,0);
        if(selected("NBT_SETTING_BOOST_MAX","30")) o.units.scale.set(30,0);
        if(selected("NBT_SETTING_BOOST_MAX","40")) o.units.scale.set(40,0);
        if(selected("NBT_SETTING_FIRST","sprint")) o.first=SprintPage;
        if(selected("NBT_SETTING_FIRST","signals")) o.first=SignalsPage;
        if(selected("NBT_SETTING_FIRST","session")) o.first=SessionPage;
        return o;
    }
};
}

#pragma once
#include "settings.h"
#include <cstdlib>
#include <cstring>

namespace suprapro {
enum LivePage { OverviewPage, SprintPage, GripPage, ApexPage, OrbitPage, ShiftPage, TracePage, VectorPage, CoolingPage, FuelPage, DrivePage, FeedsPage, SignalsPage, SessionPage, HealthPage, TyresPage, ManualPage, TravelPage, DailyPage, SportPage, TrackPage, LivePages };
const char *const liveNames[]={"Overview","Sprint","Grip","Apex","Orbit","Shift","Trace","Vector","Cooling","Fuel","Drive","Sources","Signals","Session","Health","Tyres","Manual","Travel","Daily","Sport","Track"};
static_assert(sizeof liveNames/sizeof liveNames[0]==LivePages,"Missing Live page");

struct PageSet {
    const LivePage *pages;
    int count;
    int index(LivePage page) const {
        for(int i=0;i<count;++i) if(pages[i]==page) return i;
        return -1;
    }
};
inline PageSet pagesFor(LivePage page) {
    static const LivePage drive[]={DailyPage,SportPage,TrackPage};
    static const LivePage detail[]={FeedsPage,SignalsPage,CoolingPage,FuelPage,TyresPage,HealthPage};
    static const LivePage review[]={OverviewPage,SprintPage,GripPage,ApexPage,OrbitPage,ShiftPage,TracePage,VectorPage,DrivePage,SessionPage};
    static const LivePage parked[]={ManualPage,TravelPage};
    static const PageSet sets[]={{drive,3},{detail,6},{review,10},{parked,2}};
    for(auto set:sets) if(set.index(page)>=0) return set;
    return sets[0];
}

enum { LiveTabLeft=214, LiveTabsEnd=952 };
enum class Action { Return, Check, Layout, Record, Stop, Mark, Drive, Diagnose, Review, Parked, Stint, Pit, Reset, Travel };
struct Navigation {
    bool advanced,menu=false;
    LivePage page,dashboard;
    int cursor=0;
    explicit Navigation(LivePage first,bool all=false):advanced(all),page(first),dashboard(DailyPage) {
        select(first);
    }
    void select(LivePage next) {
        page=next;
        if(page<FeedsPage || page>=DailyPage) dashboard=page;
        menu=false;
        cursor=0;
    }
    Action actions[10]={};
    int count=0;
    bool tileView[3]={};
    bool drivingPage() const { return page>=DailyPage && page<=TrackPage; }
    bool tiles() const { return drivingPage() && tileView[page-DailyPage]; }
    void layout(int direction) {
        if(!menu && drivingPage() && direction) tileView[page-DailyPage]=!tiles();
    }
    void open(bool recording) {
        menu=true;
        count=cursor=0;
        actions[count++]=Action::Return;
        actions[count++]=recording?Action::Stop:Action::Record;
        if(recording) actions[count++]=Action::Mark;
        if(page==TrackPage) {
            actions[count++]=Action::Stint;
            actions[count++]=Action::Pit;
        }
        if(page==SessionPage) actions[count++]=Action::Reset;
        if(page==TravelPage) actions[count++]=Action::Travel;
        actions[count++]=Action::Drive;
        actions[count++]=Action::Diagnose;
        actions[count++]=Action::Review;
        if(drivingPage()) actions[count++]=Action::Layout;
        if(advanced) actions[count++]=Action::Parked;
        if(!recording && drivingPage()) actions[count++]=Action::Check;
    }
    void turn(int steps) {
        if(menu) { cursor=(cursor+steps%count+count)%count; return; }
        PageSet set=pagesFor(page);
        select(set.pages[(set.index(page)+steps%set.count+set.count)%set.count]);
    }
};

enum class EngineConnection { Most, Fallback, Manager };
constexpr EngineConnection DefaultEngineConnection=EngineConnection::Manager;

struct LiveOptions {
    EngineConnection transport=DefaultEngineConnection;
    sport::Settings units;
    LivePage first=DailyPage;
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
        if(selected("NBT_SETTING_FIRST","overview")) o.first=OverviewPage;
        if(selected("NBT_SETTING_FIRST","sport")) o.first=SportPage;
        if(selected("NBT_SETTING_FIRST","track")) o.first=TrackPage;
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

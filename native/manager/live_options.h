#pragma once
#include "settings.h"
#include <cstdlib>
#include <cstring>

namespace suprapro {
enum LivePage { OverviewPage, SprintPage, SignalsPage, SessionPage, LivePages };
const char *const liveNames[]={"Overview","Sprint","Signals","Session"};
static_assert(sizeof liveNames/sizeof liveNames[0]==LivePages,"Missing Live page");

struct LiveOptions {
    sport::Settings units;
    LivePage first=OverviewPage;

    static bool selected(const char *key,const char *value) {
        const char *setting=std::getenv(key);
        return setting && !std::strcmp(setting,value);
    }
    static sport::Pressure pressureChoice(const char *key) {
        return selected(key,"bar")?sport::Bar:selected(key,"kpa")?sport::KPa:sport::Psi;
    }
    static LiveOptions load() {
        LiveOptions o;
        if(selected("NBT_SETTING_TEMPERATURE","fahrenheit")) o.units.temperature=sport::Fahrenheit;
        if(selected("NBT_SETTING_SPEED","mph")) o.units.speed=sport::Mph;
        o.units.boost=pressureChoice("NBT_SETTING_BOOST");
        o.units.oil=pressureChoice("NBT_SETTING_OIL");
        if(selected("NBT_SETTING_BOOST_MAX","20")) o.units.scale.set(20,0);
        if(selected("NBT_SETTING_BOOST_MAX","25")) o.units.scale.set(25,0);
        if(selected("NBT_SETTING_BOOST_MAX","40")) o.units.scale.set(40,0);
        if(selected("NBT_SETTING_FIRST","sprint")) o.first=SprintPage;
        if(selected("NBT_SETTING_FIRST","signals")) o.first=SignalsPage;
        if(selected("NBT_SETTING_FIRST","session")) o.first=SessionPage;
        return o;
    }
};
}

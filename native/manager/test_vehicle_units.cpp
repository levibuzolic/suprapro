#include "vehicle_units.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>

int main() {
    char dir[]="/tmp/suprapro-units-XXXXXX";
    assert(mkdtemp(dir) && !setenv("NBT_CDS_DIR",dir,1));
    nbt::app::CarData cds;
    assert(cds.init());
    suprapro::Tyres tyres;
    suprapro::VehicleUnits units;
    std::string file=std::string(dir)+"/nbt-bridge1-cds-vehicle.units";
    uint64_t now=100;
    units.poll(cds,tyres,now);
    assert(!tyres.cdsUnitReports());
    auto event=[&](int sequence,const char *json) {
        FILE *f=fopen(file.c_str(),"w");
        assert(f && fprintf(f,"%d %s\n",sequence,json)>0 && fclose(f)==0);
        now+=500;
        units.poll(cds,tyres,now);
    };
    // Full Manager NewCurrentUnitsStatusExt shape, including unrelated fields.
    const char *sample=R"({"units":{"language":12,"time":1,"consumption":1,"fuel":1,"distance":1,"airPressure":3,"speedometerDigital":1,"sportPower":1,"sportTorque":1,"electricConsumption":1,"date":1,"temperature":1}})";
    event(1,sample);
    assert(tyres.usingCdsUnits(now));
    event(1,sample);
    assert(tyres.cdsUnitReports()==1 && tyres.cdsUnitsAge(now)==500);
    const char *bad[]={R"({"units":{"airPressure":3}})", R"({"units":{"airPressure":1.5,"temperature":1}})",
        R"({"units":{"airPressure":1,"temperature":1,"temperature":2}})",
        R"({"units":{"airPressure":1,"temperature":1},"error":1})",
        R"({"units":{"airPressure":3,"temperature":1,"error":1}})", "{"};
    int seq=2;
    for(auto json:bad) {
        event(seq++,json);
        assert(!tyres.usingCdsUnits(now));
        event(seq++,sample);
        assert(tyres.usingCdsUnits(now));
    }
    assert(unlink(file.c_str())==0 && rmdir(dir)==0);
}

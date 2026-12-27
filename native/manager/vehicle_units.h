#pragma once
#include "tyres.h"
#include "pedal.h"
#include "nbt/app/car_data.hpp"

namespace suprapro {

// Read by the owner of the MOST socket. Units are configuration events, not
// sensor heartbeats. Re-reading the same SDK file must not refresh them.
class VehicleUnits {
    uint64_t next=0,last=0;
    bool seen=false;
public:
    void poll(const nbt::app::CarData &cds,Tyres &tyres,uint64_t now) {
        if(now<next) return;
        next=now+500;
        char json[pedal_json::MAX_BYTES+1];
        uint64_t sequence;
        if(!cds.read("vehicle.units",json,sizeof json,&sequence) || (seen && sequence==last)) return;
        seen=true;
        last=sequence;
        pedal_json::parser p;
        int root=pedal_json::parse(p,json);
        int units=pedal_json::member(p,root,"units");
        double pressure=0,temperature=0;
        bool valid=pedal_json::member(p,units,"error")==pedal_json::NO_NODE &&
            pedal_json::number(p,units,"airPressure",1,3,pressure) && pressure==int(pressure) &&
            pedal_json::number(p,units,"temperature",1,2,temperature) && temperature==int(temperature);
        tyres.observeCdsUnits(now,valid?unsigned(pressure):0,valid?unsigned(temperature):0);
    }
};
}

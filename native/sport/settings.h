#ifndef SUPRAPRO_SPORT_SETTINGS_H
#define SUPRAPRO_SPORT_SETTINGS_H
namespace sport {
enum Pressure { Psi, Bar, KPa };
enum Sweep { Flat, Soft, Round };
enum Temperature { Celsius, Fahrenheit };
enum Speed { Kmh, Mph };

// Display scale in gauge PSI, independent of the chosen readout unit.
struct BoostScale {
    int maximum,highMark; // Zero disables the optional outer line.
    enum { Minimum=-5 };
    BoostScale():maximum(15),highMark(0) {}
    bool set(int top,int start) {
        if(top<15 || top>60 || start<0 || start>=top) return false;
        maximum=top;
        highMark=start;
        return true;
    }
    double angle(double psi) const {
        if(psi<=Minimum) return 135;
        if(psi>=maximum) return 405;
        return 135+270*(psi-Minimum)/(maximum-Minimum);
    }
};

struct Settings {
    BoostScale scale;
    Temperature temperature;
    Speed speed;
    Pressure boost, oil, tyres;
    Sweep sweep;
    Settings():temperature(Celsius),speed(Kmh),boost(Psi),oil(Psi),tyres(Psi),sweep(Soft) {}
    double degrees(double c) const { return temperature==Fahrenheit?c*1.8+32:c; }
    const char *degreeUnit() const { return temperature==Fahrenheit?"°F":"°C"; }
    double velocity(double mph) const { return speed==Mph?mph:mph*1.609344; }
    const char *speedUnit() const { return speed==Mph?"mph":"km/h"; }
};
inline double pressure(double psi,Pressure p) {
    return p==Psi?psi:psi*(p==Bar?0.06894757293:6.894757293);
}
inline const char *unit(Pressure p) { return p==Psi?"PSI":p==Bar?"bar":"kPa"; }
inline int precision(Pressure p) { return p==Psi?1:p==Bar?2:0; }
}
#endif

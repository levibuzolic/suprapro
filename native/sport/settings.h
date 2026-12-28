#ifndef SUPRAPRO_SPORT_SETTINGS_H
#define SUPRAPRO_SPORT_SETTINGS_H
namespace sport {
enum Pressure { Psi, Bar, KPa };
enum Sweep { Flat, Soft, Round };
enum Temperature { Celsius, Fahrenheit };
enum Speed { Kmh, Mph };

inline double pressure(double psi,Pressure p) {
    return p==Psi?psi:psi*(p==Bar?0.06894757293:6.894757293);
}
// Bounds and ticks are in display units. All incoming samples stay in PSI.
struct BoostRange {
    Pressure unit;
    double low,high;
    double displayAngle(double value) const {
        if(value<=low) return 135;
        if(value>=high) return 405;
        return 135+270*(value-low)/(high-low);
    }
    double angle(double psi) const { return displayAngle(pressure(psi,unit)); }
};

// Keep stored presets and custom high marks in PSI across unit changes.
struct BoostScale {
    int maximum,highMark; // Zero disables the optional outer line.
    enum { DefaultMax=15 };
    BoostScale():maximum(DefaultMax),highMark(0) {}
    bool set(int top,int start) {
        if(top<DefaultMax || top>60 || start<0 || start>=top) return false;
        maximum=top;
        highMark=start;
        return true;
    }
    BoostRange range(Pressure u) const {
        const double low=u==Psi?-5:u==Bar?-.3:-30;
        const double top=maximum==DefaultMax && u!=Psi?(u==Bar?1.:100.):pressure(maximum,u);
        BoostRange bounds={u,low,top};
        return bounds;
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
inline const char *unit(Pressure p) { return p==Psi?"PSI":p==Bar?"bar":"kPa"; }
inline int precision(Pressure p) { return p==Psi?1:p==Bar?2:0; }
}
#endif

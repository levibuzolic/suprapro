#ifndef SUPRALINK_SPORT_SETTINGS_H
#define SUPRALINK_SPORT_SETTINGS_H
namespace sport {
enum Pressure { Psi, Bar, KPa };
enum Sweep { Flat, Soft, Round };
enum Temperature { Celsius, Fahrenheit };
enum Speed { Kmh, Mph };

struct Settings {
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

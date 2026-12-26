#ifndef SUPRALINK_SPORT_BOOST_HISTORY_H
#define SUPRALINK_SPORT_BOOST_HISTORY_H
#include <stdint.h>

namespace sport {
// Reduce a replay window or a buffer of timestamped source readings.
// Keep the maximum in PSI so changing display units never rounds the history.
struct BoostHistory {
    enum { Duration=30000 };
    uint64_t now;
    double psi;
    bool valid;
    explicit BoostHistory(uint64_t end):now(end),psi(0),valid(false) {}
    void sample(uint64_t at,double value) {
        if(at>now || now-at>=Duration || !__builtin_isfinite(value)) return;
        if(!valid || value>psi) psi=value;
        valid=true;
    }
};
}
#endif

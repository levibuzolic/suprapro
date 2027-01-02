#pragma once
// Included by driving.h within suprapro, after the shared driving gauges.
namespace driving {

// Sprint's five segments per thousand RPM, expanded to the full header.
// The scale is fixed. Keep the number visible beyond the last segment.
inline void trackRevs(Gauges &g) {
    Canvas &out=g.out;
    const double rpm=g.present(RPM)?g.s.value[RPM]:0;
    out.text("RPM",24,37,17,muted);
    out.text(g.number(RPM,rpm),166,37,35,g.colour(RPM),Right,true);
    for(int i=0;i<=7;++i) {
        char label[]={char('0'+i),0};
        out.text(i==7 && g.rpmOverflow()?"7+":label,190+151*i,16,16,i>=6?red:muted,Centre,true);
    }
    for(int i=0;i<35;++i) {
        int x=190+151*(i/5)+30*(i%5);
        int fill=std::max(0,std::min(26,int((rpm-200*i)*26/200+.5)));
        out.bar(x,31,26,22,BarRadius,fill,i>=30?redZone:track,i>=30?red:i>=27?amber:ink);
    }
}

inline void trackFluid(Gauges &g,int x,unsigned ch,const TrackStint::Peak &peak) {
    Canvas &out=g.out;
    out.box(x,70,416,234,surface,PanelRadius);
    g.bars(ch,x+14,240,388,112);
    out.icon(ch,x+38,101,blue);
    out.text(ch==OIL?"ENGINE OIL":"COOLANT",x+65,101,20,muted);
    out.text(g.opts.degreeUnit(),x+392,101,21,muted,Right);
    out.text(g.number(ch,g.opts.degrees(g.s.value[ch])),x+208,181,134,g.colour(ch),Centre,true);
    out.box(x+24,247,368,1,divider);
    out.text("STINT PEAK",x+24,275,17,muted);
    char buf[24];
    if(peak.valid) snprintf(buf,sizeof buf,"%.0f°",g.opts.degrees(peak.celsius));
    out.text(peak.valid?buf:"–",x+392,275,28,peak.valid?blue:dim,Right,true);
}

// Rounded instrument spans in the selected display unit. Saturate only the
// arc and pointer. Pressure reference and warning thresholds are unverified.
inline void trackPressure(Gauges &g) {
    Canvas &out=g.out;
    const Pressure units=g.opts.oil;
    const double value=pressure(g.s.value[PRESSURE],units);
    const unsigned top=units==Psi?90:units==Bar?6:600;
    const bool valid=g.present(PRESSURE);
    const int x=640,y=208;
    const double angle=135+270*std::min(1.,std::max(0.,value/top));
    out.arc(x,y,131,135,405,12,track,Soft);
    if(valid) {
        out.arc(x,y,131,135,angle,12,blue,Soft);
        out.tick(x,y,angle,122,141,3,ink);
    }
    for(int i=0;i<=30;++i) {
        const double a=135+9*i;
        out.tick(x,y,a,i%5?113:104,119,i%5?1.25:2.5,i%5?dim:ink);
        if(i%10) continue;
        char label[8];
        snprintf(label,sizeof label,"%u",top*i/30);
        out.text(label,x+int(std::round(92*cos(a*Canvas::rad))),
                 y+int(std::round(92*sin(a*Canvas::rad))),17,muted,Centre,true);
    }
    out.text(g.number(PRESSURE,value,precision(units)),x,y-6,82,g.colour(PRESSURE),Centre,true);
    out.text(unit(units),x,y+47,18,muted,Centre);
    out.text("OIL PRESSURE",x,y+87,18,ink,Centre);
    if(valid && value>top) out.text("ABOVE SCALE",x,y-80,15,muted,Centre);
}

} // namespace driving

inline void drawTrack(Canvas &out,const View &view,const Settings &opts,const Tyres &tyres,
                      const TrackStint &stint,bool pit,const PanelHistory *history=nullptr) {
    const snapshot &s=view.s;
    driving::Gauges g={out,s,opts,{},history};
    if(pit) {
        out.text("PIT REVIEW",24,36,25,blue);
        out.text(stint.interrupted?"GAPS IN STINT DATA":"STATIONARY",1256,36,18,stint.interrupted?amber:muted,Right);
    } else driving::trackRevs(g);
    driving::trackFluid(g,22,OIL,stint.oil);
    driving::trackPressure(g);
    driving::trackFluid(g,842,COOLANT,stint.coolant);
    out.box(22,318,1236,90,surface,PanelRadius);
    if(pit) {
        driving::Wheels{view.s,opts,tyres}.row(out);
        out.box(994,336,1,54,divider);
    } else {
        g.bars(INTAKE,36,397,388,64);
        out.icon(INTAKE,60,363,blue);
        out.text("INTAKE AIR",87,363,19,muted);
        out.text(g.number(INTAKE,opts.degrees(s.value[INTAKE])),339,363,46,g.colour(INTAKE),Right,true);
        out.text(opts.degreeUnit(),354,363,20,muted);
        out.box(437,337,1,52,divider);
        const uint64_t needed=BIT(RPM)|BIT(PRESSURE)|BIT(OIL)|BIT(COOLANT)|BIT(INTAKE);
        const bool complete=(s.valid&needed)==needed;
        const char *status=!complete?"INCOMPLETE DATA":stint.interrupted?"GAPS IN STINT DATA":
                           stint.active?"STINT ACTIVE":"CLOSED COURSE";
        out.text(status,640,363,20,!complete || stint.interrupted?amber:muted,Centre);
        out.box(842,337,1,52,divider);
    }
    out.text(!stint.started || stint.active?"STINT":pit?"LAST":"LAST STINT",pit?1018:866,363,pit?18:20,muted);
    char buf[32];
    const uint64_t t=stint.seconds(s.time);
    snprintf(buf,sizeof buf,"%02u:%02u:%02u",unsigned(t/3600),unsigned(t/60%60),unsigned(t%60));
    out.text(!stint.started?"–":t>=360000?"99:59:59+":buf,1234,363,30,stint.started?ink:dim,Right,true);
}

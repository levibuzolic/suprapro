#pragma once
// Included inside suprapro after the shared driving helpers.
inline void drawDaily(Canvas &out,const View &view,const Settings &opts,const Tyres &tyres,const PanelHistory *history=nullptr) {
    const snapshot &s=view.s;
    driving::Gauges g={out,s,opts,{},history};
    // A continuous scale, without inferring a warm or safe band.
    const int x=640,y=218,top=opts.temperature==Fahrenheit?300:150;
    const double oil=opts.degrees(s.value[OIL]);
    out.arc(x,y,180,135,405,12,track,Soft);
    if(g.present(OIL)) {
        const double angle=135+270*std::max(0.,std::min(oil/top,1.));
        out.arc(x,y,180,135,angle,12,blue,Soft);
        out.tick(x,y,angle,169,192,3,ink);
    }
    for(int i=0;i<=30;i++) {
        double angle=135+9*i;
        out.tick(x,y,angle,i%5?157:148,166,i%5?1.5:3,i%5?dim:ink);
        if(i%5) continue;
        snprintf(g.buf,sizeof g.buf,"%d",top*i/30);
        out.scaleLabel(g.buf,x,y,angle,128,muted);
    }
    out.icon(OIL,x,142,muted);
    out.text(g.number(OIL,oil),x,216,106,g.colour(OIL),Centre,true);
    out.text(opts.degreeUnit(),x,284,22,muted,Centre);
    out.text("ENGINE OIL",x,346,20,ink,Centre);
    if(g.present(OIL) && (oil<0 || oil>top))
        out.text(oil<0?"BELOW SCALE":"ABOVE SCALE",x,383,16,amber,Centre);
    out.box(22,18,396,390,surface,PanelRadius);
    const unsigned channels[]={COOLANT,TRANS,PRESSURE};
    const char *names[]={"Coolant","Gearbox","Oil pressure"};
    for(int i=0;i<3;++i) {
        const unsigned ch=channels[i];
        const int cy=83+130*i;
        if(i) out.box(46,cy-65,348,1,divider);
        g.bars(ch,36,cy+54,368,95);
        out.icon(ch,60,cy,muted);
        out.text(names[i],92,cy,21,muted);
        const bool oilPressure=ch==PRESSURE;
        const double value=oilPressure?pressure(s.value[ch],opts.oil):opts.degrees(s.value[ch]);
        out.text(g.number(ch,value,oilPressure?precision(opts.oil):0),344,cy,46,g.colour(ch),Right,true);
        out.text(oilPressure?unit(opts.oil):opts.degreeUnit(),356,cy+5,17,muted);
    }
    const driving::Wheels wheels{s,opts,tyres};
    char buf[24];
    const char *state=wheels.state(buf);
    out.box(836,18,422,248,surface,PanelRadius);
    out.text("TYRES",860,50,17,muted);
    out.text(state,1034,50,16,*state?amber:muted,Centre);
    snprintf(g.buf,sizeof g.buf,"%s  /  %s",unit(opts.tyres),opts.degreeUnit());
    out.text(g.buf,1234,50,17,muted,Right);
    out.box(860,78,374,1,divider);
    out.box(1047,97,1,148,divider);
    for(int i=0;i<4;++i) {
        const int x=858+202*(i%2),y=126+90*(i/2);
        const unsigned p=FL_P+2*i,t=p+1;
        const bool oldP=wheels.held(Tyres::Pressure), oldT=wheels.held(Tyres::Temperature);
        const Color heat=oldT?dim:tyreColour(tires::defaults(),s.value[t],g.present(t));
        out.box(x,y-20,5,40,heat,MarkerRadius);
        out.text(driving::corner(i),x+14,y,15,muted);
        out.text(g.number(p,pressure(s.value[p],opts.tyres),precision(opts.tyres)),
                 x+107,y,30,oldP?muted:g.colour(p),Right,true);
        snprintf(buf,sizeof buf,"%.0f°",opts.degrees(s.value[t]));
        out.text(g.present(t)?buf:"–",x+177,y,25,heat,Right,true);
    }
    out.box(836,280,422,128,surface,PanelRadius);
    out.box(1047,300,1,88,divider);
    for(auto ch:{INTAKE,OUTSIDE}) {
        int x=ch==INTAKE?940:1152;
        g.bars(ch,x-94,398,188,65);
        out.text(ch==INTAKE?"INTAKE AIR":"OUTSIDE",x,313,16,muted,Centre);
        out.text(g.number(ch,opts.degrees(s.value[ch])),x+25,365,46,g.colour(ch),Right,true);
        out.text(opts.degreeUnit(),x+35,370,17,muted);
    }
}

inline void sportHeader(Frame<Canvas> &f) {
    Canvas &out=f.out;
    const snapshot &s=f.s;
    const Settings &opts=f.opts;
    f.unavailable=!(s.valid&BIT(RPM));
    f.header();
    f.unavailable=!(s.valid&BIT(BOOST));
    f.dial(231);
    out.tick(213,231,opts.scale.range(opts.boost).angle(0),154,174,3,ink);
    if(const char *overflow=driving::boostOverflow(s,opts))
        out.text(overflow,213,404,15,amber,Centre);
    f.unavailable=false;
}
inline void drawSport(Canvas &out,const View &view,const Settings &opts,const Feeds &feeds,const LiveTrace &trace) {
    const snapshot &s=view.s;
    Frame<Canvas> f={out,s,opts,feeds.trail,false,false,view.peak,{}};
    sportHeader(f);
    f.forces(1068);
    if(!feeds.trail.fresh(s.time)) out.text("–",1068,384,26,dim,Centre);
    driving::Gauges g={out,s,opts,{},&trace.panels};
    f.panel(436,48,408,232);
    out.text("BOOST",460,75,16,muted);
    out.text(unit(opts.boost),526,75,16,muted);
    out.text("8 SEC",820,75,16,muted,Right);
    const LabFrame<Canvas> plot(f,trace.mask);
    const auto axis=plot.traceAxis(trace.history,0,BOOST);
    const int digits=opts.boost==Bar?1:0;
    out.text(f.num(axis.high,digits),498,102,16,muted,Right,true);
    out.text(f.num(axis.low,digits),498,183,16,muted,Right,true);
    for(int i=0;i<=8;i++) out.box(508+39*i,99,1,88,divider);
    out.box(508,99+88*(1-axis.level(0)),312,1,dim);
    double previous=0;
    for(int i=0;i<=InputTrace::Steps;i++) {
        if(!(trace.mask[i]&BIT(BOOST))) continue;
        double px=508+312.*i/InputTrace::Steps;
        double py=99+88*(1-axis.level(plot.traceValue(trace.history.samples[i],0)));
        if(i && trace.mask[i-1]&BIT(BOOST))
            out.line(px-312./InputTrace::Steps,previous,px,py,3,blue,true);
        if(i==InputTrace::Steps && g.present(BOOST)) out.box(px-4,py-4,8,8,ink,4);
        previous=py;
    }
    out.box(460,207,360,1,divider);
    g.bars(AFR,448,270,180,48);
    g.bars(INTAKE,652,270,180,48);
    out.text("AFR",460,244,16,muted);
    out.text(g.number(AFR,s.value[AFR],1),608,244,35,g.colour(AFR),Right,true);
    out.box(640,224,1,40,divider);
    out.text("INTAKE",662,244,16,muted);
    out.text(g.number(INTAKE,opts.degrees(s.value[INTAKE])),790,244,35,g.colour(INTAKE),Right,true);
    out.text(opts.degreeUnit(),798,247,16,muted);
    f.panel(436,294,408,116);
    out.text("ACCEL",460,328,16,muted);
    out.bar(537,323,188,10,BarRadius,g.present(PEDAL)?int(1.88*s.value[PEDAL]+.5):0,track,blue);
    out.text(g.number(PEDAL,s.value[PEDAL]),797,328,28,g.colour(PEDAL),Right,true);
    out.text("%",803,328,17,muted);
    const int brake=feeds.brake(s.time);
    out.text("BRAKE",460,377,16,muted);
    LabFrame<Canvas> lab(f,nullptr,brake);
    lab.contactLamp(724,377,8);
    out.text(lab.contactText(),820,377,25,brake<0?dim:brake?red:ink,Right);
}

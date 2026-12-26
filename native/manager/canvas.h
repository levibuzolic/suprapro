#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "frame.h"

namespace suprapro {
using namespace sport;
struct Glyph { int key,offset,left,top,width,height,advance; };
#include "glyphs.inc"

// XRGB8888 in the SDK's native byte order. No per-frame allocations.
struct Canvas {
    uint32_t *pixels;
    bool missingGlyph=false;
    explicit Canvas(uint32_t *p):pixels(p) {}
    static constexpr double rad=3.141592653589793/180;
    void pixel(int x,int y,Color c,double alpha) {
        if(unsigned(x)>=Width || unsigned(y)>=Height || alpha<=0) return;
        auto &p=pixels[y*Width+x];
        p=alpha>=1?c:blend(p,c,alpha);
    }
    void box(double x,double y,double w,double h,Color c,double r=0) {
        if(w<=0 || h<=0) return;
        r=std::min(r,std::min(w,h)*.5);
        for(int j=std::max(0,int(floor(y)));j<std::min(double(Height),y+h);j++) {
            double dy=std::max(0.,std::abs(j+.5-y-h*.5)-h*.5+r);
            double inset=r-sqrt(std::max(0.,r*r-dy*dy));
            double a=x+inset,b=x+w-inset;
            int start=std::max(0,int(ceil(a))),end=std::min(int(Width),int(floor(b)));
            if(start<end) std::fill(pixels+j*Width+start,pixels+j*Width+end,c);
            if(a<ceil(a)) pixel(int(floor(a)),j,c,ceil(a)-a);
            if(b>floor(b)) pixel(int(floor(b)),j,c,b-floor(b));
        }
    }
    void bar(int x,int y,int w,int h,int r,int fill,Color track,Color active) {
        box(x,y,w,h,track,r);
        if(fill>0) box(x,y,fill,h,active,r);
    }
    void verticalBar(int x,int y,int w,int h,int r,int fill,Color track,Color active) {
        box(x,y,w,h,track,r);
        if(fill>0) box(x,y+h-fill,w,fill,active,r);
    }
    void line(double x,double y,double u,double v,double width,Color c,bool rounded=false) {
        double dx=u-x,dy=v-y,len=sqrt(dx*dx+dy*dy),r=width*.5;
        if(!len) { box(x-r,y-r,width,width,c,r); return; }
        dx/=len; dy/=len;
        for(int j=int(std::min(y,v)-r-1);j<std::max(y,v)+r+1;j++)
            for(int i=int(std::min(x,u)-r-1);i<std::max(x,u)+r+1;i++) {
                double a=(i+.5-x)*dx+(j+.5-y)*dy;
                double b=std::abs((i+.5-x)*dy-(j+.5-y)*dx);
                double gap=std::max(-a,a-len);
                double d=rounded?(gap>0?sqrt(gap*gap+b*b):b)-r:std::max(gap,b-r);
                pixel(i,j,c,.5-d);
            }
    }
    void segment(double x,double y,double u,double v,double width,Color c,double opacity) {
        line(x,y,u,v,width,blend(bg,c,opacity),true);
    }
    void tick(int x,int y,double angle,double a,double b,double w,Color c) {
        double dx=cos(angle*rad),dy=sin(angle*rad);
        line(x+a*dx,y+a*dy,x+b*dx,y+b*dy,w,c);
    }
    void arc(double x,double y,double r,double a,double b,double w,Color c,Sweep style=Flat) {
        if(a==b) return;
        if(a>b) std::swap(a,b);
        double outer=r+w*.5+.5,inner=std::max(0.,r-w*.5-.5);
        double ax=cos(a*rad),ay=sin(a*rad),bx=cos(b*rad),by=sin(b*rad);
        // Scan only the two spans of the annulus on each row.
        for(int j=int(y-outer);j<=y+outer;j++) {
            double dy=j+.5-y;
            double edge=sqrt(std::max(0.,outer*outer-dy*dy));
            double hole=sqrt(std::max(0.,inner*inner-dy*dy));
            for(int i=int(x-edge);i<=x+edge;i++) {
                if(i+.5>x-hole && i+.5<x+hole) i=int(x+hole);
                double dx=i+.5-x;
                double alpha=w*.5+.5-std::abs(sqrt(dx*dx+dy*dy)-r);
                if(b-a<360) {
                    double start=ax*dy-ay*dx,end=by*dx-bx*dy;
                    alpha=std::min(alpha,.5+(b-a>180?std::max(start,end):std::min(start,end)));
                }
                pixel(i,j,c,alpha);
            }
        }
        if(style!=Flat) {
            double cap=style==Round?w*.5:std::min(w*.5,double(BarRadius));
            double inset=w*.5-cap;
            for(double t:{a,b}) {
                double dx=cos(t*rad),dy=sin(t*rad);
                line(x+(r-inset)*dx,y+(r-inset)*dy,x+(r+inset)*dx,y+(r+inset)*dy,2*cap,c,true);
            }
        }
    }
    void pointer(int cx,int cy,double a,double r,double length,double w,Color c) {
        double dx=cos(a*rad),dy=sin(a*rad);
        int x=int(cx+r*dx),y=int(cy+r*dy);
        for(int j=y-20;j<=y+20;j++) for(int i=x-20;i<=x+20;i++) {
            double u=i+.5-cx,v=j+.5-cy,d=u*dx+v*dy-r;
            pixel(i,j,c,.5+std::min(length-d,d*w/(2*length)-std::abs(u*dy-v*dx)));
        }
    }
    // The dashboard uses ASCII plus degree, multiplication, minus and en dash.
    void text(const char *str,int x,int y,int size,Color c,Align align=Left,bool=false) {
        const Glyph *row[64];
        int n=0,w=0;
        for(auto p=(const unsigned char*)str;*p;) {
            unsigned cp=*p++;
            if(cp>=128) {
                cp&=cp<224?31:15;
                while((*p&192)==128) cp=(cp<<6)|(*p++&63);
            }
            int key=(size<<16)+cp;
            auto end=glyphs+sizeof(glyphs)/sizeof(Glyph);
            auto g=std::lower_bound(glyphs,end,key,[](const Glyph &g,int k){return g.key<k;});
            if(g==end || g->key!=key || n==64) {
#ifndef __arm__
                fprintf(stderr,"Missing glyph %s, size %d, char %u\n",str,size,cp);
#endif
                missingGlyph=true;
                return;
            }
            row[n++]=g;
            w+=g->advance;
        }
        x-=align==Right?w:align==Centre?w/2:0;
        for(int k=0;k<n;k++) {
            auto &g=*row[k];
            auto src=masks+g.offset;
            for(int j=0;j<g.height;j++) for(int i=0;i<g.width;i++)
                pixel(x+g.left+i,y+g.top+j,c,*src++/255.);
            x+=g.advance;
        }
    }
    void scaleLabel(const char *str,int x,int y,double a,double r,Color c) {
        text(str,x+int(round(r*cos(a*rad))),y+int(round(r*sin(a*rad))),22,c,Centre,true);
    }
    void icon(int ch,int x,int y,Color c) {
        if(ch==TRANS) {
            arc(x,y,8,0,360,2,c); arc(x,y,3,0,360,2,c);
            for(int i=0;i<8;i++) tick(x,y,i*45,8,12,4,c);
        } else if(ch==INTAKE) {
            for(int i=-1;i<=1;i++) line(x-12,y+5*i,x+9-4*std::abs(i),y+5*i,2,c,true);
            arc(x+5,y-8,3,-90,90,2,c); arc(x+5,y+8,3,-90,90,2,c);
        } else if(ch==COOLANT) {
            arc(x,y,4,0,360,2,c); box(x-1,y-11,2,9,c);
            for(int i=0;i<3;i++) box(x+2,y-10+3*i,4,2,c);
            for(int i=-3;i<3;i++) line(x+i*4,y+8+(i%2?1:-1),x+i*4+4,y+8+(i%2?-1:1),2,c,true);
        } else {
            const int path[][2]={{-13,-5},{-8,-5},{-5,-2},{4,-2},{12,-6},{14,-3},{5,2},{3,6},{-5,6},{-13,-2},{-13,-5}};
            for(int i=1;i<11;i++) line(x+path[i-1][0],y+path[i-1][1],x+path[i][0],y+path[i][1],2,c,true);
            box(x-5,y-7,8,2,c); box(x-2,y-5,2,3,c); box(x+10,y+2,4,5,c,2);
        }
    }
};
}

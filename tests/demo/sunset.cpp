// SPDX-License-Identifier: GPL-3.0-or-later
// Procedural landscape. Draw to BGRA for FFmpeg, or pass a frame number for a PNG.
#include <cairo.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <random>

using namespace std;
constexpr int W=1280,H=720, lake=450;
static cairo_t *c;
static mt19937 gen;
static double rand01() { return double(gen()) / gen.max(); }
static double channel(int rgb,int shift) { return ((rgb>>shift)&255)/255.; }
static void paint(int rgb,double opacity=1) {
    cairo_set_source_rgba(c,channel(rgb,16),channel(rgb,8),channel(rgb,0),opacity);
}
static void stop(cairo_pattern_t *p,double pos,int rgb,double opacity=1) {
    cairo_pattern_add_color_stop_rgba(p,pos,channel(rgb,16),channel(rgb,8),channel(rgb,0),opacity);
}
static void fill(cairo_pattern_t *p,double y,double h) {
    cairo_set_source(c,p);
    cairo_rectangle(c,0,y,W,h);
    cairo_fill(c);
    cairo_pattern_destroy(p);
}
static void disk(double x,double y,double r) {
    cairo_arc(c,x,y,r,0,6.28319);
    cairo_fill(c);
}
static void pine(double x,double y,double h) {
    cairo_move_to(c,x,y-h);
    auto state=gen;
    for(int dir:{1,-1}) {
        for(int i=1;i<=12;i++) {
            double j=dir>0?i:13-i;
            double b=h*j/12;
            double a=dir*(0.082+rand01()*0.122)*b;
            double z=y-h+b;
            if(dir>0) cairo_line_to(c,x+a*.32,z-h*.075);
            cairo_line_to(c,x+a,z-h*.03);
            cairo_line_to(c,x+a*.63,z-h*.036);
            cairo_line_to(c,x+a*.89,z);
            if(dir<0) cairo_line_to(c,x+a*.3,z-h*.06);
        }
    }
    gen=state;
    cairo_close_path(c);
    cairo_fill(c);
}
static void mountain(int layer,int col,double time) {
    double step=2;
    double offset=time*(50+layer*26);
    double peaks[]={225,169,129,111,85};
    auto height=[=](double x) {
        double u=x+offset+layer*53;
        double a=0;
        for(int i=0;i<6;i++) {
            double f=0.012*pow(2.15,i);
            a+=sin(u*f+layer*1.6+i*2.7)*pow(.51,i);
        }
        double v=min(1.,abs(x+offset-740-layer*4)/690);
        double h=peaks[layer]*(.18+v*v)+a*(21-layer*2);
        return max(0.,h-layer*7);
    };
    paint(col);
    cairo_move_to(c,0,lake);
    for(int x=0;x<=W;x+=step) cairo_line_to(c,x,lake-height(x));
    cairo_line_to(c,W,lake);
    cairo_fill(c);
    if(layer>=3) {
        for(int x=0;x<=W;x+=3) {
            double h=height(x);
            double r=rand01();
            if(h>=3) pine(x,lake-h+3,min(h,layer==4?22.:11.)*(.25+.75*r));
        }
    }
}
static void shore(bool right,double t,int col) {
    cairo_save(c);
    if(right) { cairo_translate(c,W,0); cairo_scale(c,-1,1); }
    double dx=t*(right?100:-165);
    double w=(right?365:460)+dx;
    auto edge=[=](double x) {
        return 660.-(w-x)*.286+7*sin((x-dx)*.04)+4*sin((x-dx)*.081)+(right?22:-18);
    };
    paint(col);
    cairo_move_to(c,0,H);
    for(int x=0;x<w;x+=3) cairo_line_to(c,x,edge(x));
    cairo_line_to(c,w+200,H);
    cairo_fill(c);
    for(int i=0;i<54;i++) {
        double x=(w-dx+180)*rand01()-175+dx;
        double h=25+(w-x)*(.02+.39*rand01());
        if(x>-60) pine(x,edge(x)+5,h);
    }
    for(int i=0;i<4;i++) {
        double x=w-426+i*75+rand01()*46;
        double h=(right?280:365)*(1-i*.17)*(.84+.3*rand01());
        pine(x,edge(x)+7,h);
    }
    cairo_restore(c);
}
static void frame(double t) {
    gen.seed(1984);
    double sx=805-275*t, sy=166+230*t;
    auto p=cairo_pattern_create_linear(0,0,0,lake);
    stop(p,0,0x555688); stop(p,.29,0xbc728b); stop(p,.57,0xff946b);
    stop(p,.83,0xffc674); stop(p,1,0xffdc95);
    fill(p,0,lake);
    p=cairo_pattern_create_linear(0,0,0,lake);
    stop(p,0,0x22274f,t); stop(p,.59,0x983f6a,t); stop(p,1,0xff784d,t);
    fill(p,0,lake);
    p=cairo_pattern_create_radial(sx,sy,45,sx,sy,430);
    stop(p,0,0xffdd85,.98); stop(p,.24,0xffab5d,.67); stop(p,1,0xff9f58,0);
    fill(p,0,lake);
    paint(0xfff5c5);
    disk(sx,sy,68);
    for(int i=0;i<31;i++) {
        double x=rand01()*1810-350+t*(46+154*rand01()), y=30+rand01()*312;
        double r=50+rand01()*180, h=3+rand01()*22;
        h*=1.-.72*exp(-pow((x-sx)/r,2)-pow((y-sy)/90.,2));
        paint(i%4==0?0xffdc9e:0xff9d79,.18+.18*rand01());
        cairo_move_to(c,x-r,y);
        for(int j=0;j<=32;j++) {
            double u=j/32.;
            cairo_line_to(c,x+r*(2*u-1),y-h*sin(3.14159*u)*(.4+.49*sin(u*9)+rand01()*.35));
        }
        cairo_line_to(c,x+r,y+1);
        cairo_fill(c);
    }
    int colors[]={0xcb6c68,0x9d526b,0x694567,0x403959,0x202c48};
    for(int i=0;i<5;i++) mountain(i,colors[i],t);
    cairo_save(c);
    cairo_rectangle(c,0,lake,W,H-lake);
    cairo_clip(c);
    cairo_translate(c,0,lake*2.);
    cairo_scale(c,1,-1);
    // Mirror the skyline beneath a second gradient to tint the lake.
    cairo_set_source_surface(c,cairo_get_target(c),0,0);
    cairo_paint(c);
    cairo_restore(c);
    p=cairo_pattern_create_linear(0,lake,0,H);
    stop(p,0,0x8e6988,.26); stop(p,.27,0x575886,.65); stop(p,1,0x143050,1);
    fill(p,lake,H-lake);
    p=cairo_pattern_create_radial(sx,lake+45,0,sx,lake+45,235);
    stop(p,0,0xffcc79,.93); stop(p,1,0xff975e,0);
    fill(p,lake,H-lake);
    for(int i=0;i<1700;i++) {
        double u=rand01(), v=rand01();
        double y=lake+u*270, phase=rand01()*42;
        double x=i%3==0?sx+(v-.5)*(86+340*u):v*W;
        double w=(3+rand01()*85)*(.14+u), a=.5+.5*sin(t*39+phase);
        if(i%3==0) paint(rand01()>.44?0xffefa8:0xffac56,a*(1-.66*u));
        else paint(rand01()>.45?0xfda08a:0x263552,a*.5);
        cairo_rectangle(c,x-w*.5+7*sin(t*31+phase),y,w,.3+u*3.1*rand01());
        cairo_fill(c);
    }
    for(int i=0;i<5;i++) {
        double x=380+980*t-60*i;
        double y=142-71*sin(t*6-i*.2)+abs(i-2)*19+8*sin(i*7.);
        double flap=sin(t*104+i)*5;
        double r=14+i%3*3;
        paint(0x282640);
        cairo_move_to(c,x,y);
        cairo_curve_to(c,x-4,y-8,x-r+4,y-10+flap,x-r,y-6+flap);
        cairo_curve_to(c,x-r*.6,y-8+flap,x-2,y+2,x,y+3);
        cairo_curve_to(c,x+3,y,x+r*.6,y-8+flap,x+r,y-7+flap);
        cairo_curve_to(c,x+r*.4,y-10+flap,x+4,y-6,x,y);
        cairo_fill(c);
    }
    shore(true,t,0x101e35);
    shore(false,t,0x0d182e);
}
int main(int argc,char **argv) {
    auto surface=cairo_image_surface_create(CAIRO_FORMAT_RGB24,W,H);
    c=cairo_create(surface);
    if(argc>1) {
        frame(atoi(argv[1])/900.);
        cairo_surface_write_to_png(surface,"frame.png");
    } else for(int i=0;i<900;i++) {
        frame(i/900.);
        cairo_surface_flush(surface);
        if(fwrite(cairo_image_surface_get_data(surface),4,W*H,stdout)!=W*H) return 1;
    }
    cairo_destroy(c);
    cairo_surface_destroy(surface);
}

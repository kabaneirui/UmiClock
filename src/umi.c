#include "umi.h"
#include "panorama.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t Color;
enum { INK=0x0c123b, CREAM=0xfff7dc, GOLD=0xffcf79, ICE=0xbbe9ff };
static int min2(int a, int b) { return a < b ? a : b; }
static int max2(int a, int b) { return a > b ? a : b; }
static int clamp(int x, int hi) { return min2(max2(x,0),hi); }
static uint32_t hash(uint32_t x) {
    x ^= x>>16; x *= 0x7feb352d; x ^= x>>15; x *= 0x846ca68b; return x^(x>>16);
}
static Color mix(Color a, Color b, int level) {
    int q=256-level;
    return ((((a&0xff00ff)*q + (b&0xff00ff)*level)>>8)&0xff00ff)
          |((((a&0x00ff00)*q + (b&0x00ff00)*level)>>8)&0x00ff00);
}
static void box(Scene *s,int x,int y,int w,int h,Color c) {
    int x1=min2(x+w,s->w), y1=min2(y+h,s->h);
    for(int j=max2(y,0);j<y1;j++)
        for(int i=max2(x,0);i<x1;i++) s->pixels[j*s->w+i]=c;
}
static void glow(Scene *s,int x,int y,int r,int a,Color c) {
    for(int j=max2(y-r,0);j<=min2(s->h-1,y+r);j++)
        for(int i=max2(x-r,0);i<=min2(s->w-1,x+r);i++) {
            int m=r*r-(j-y)*(j-y)-(i-x)*(i-x);
            Color *p=&s->pixels[j*s->w+i];
            if(m>0) *p=mix(*p,c, a*m/(r*r));
        }
}
static void sparkle(Scene *s,int x,int y,int r,Color c) {
    box(s,x-r+1,y,2*r-1,1,c);
    box(s,x,y-r,1,2*r+1,c);
    if(r>3) box(s,x-1,y-1,3,3,c);
}
static void heart(Scene *s,int x,int y,int size,Color c) {
    static const int bits[]={0x66,0xff,0xff,0xff,0x7e,0x3c,0x18};
    for(int j=0;j<7;j++) for(int i=0;i<8;i++)
        if(bits[j]&(1<<i)) box(s,x+i*size,y+j*size,size,size,c);
    box(s,x+size,y+size,size,size,CREAM);
}

void viewport(Scene *s,int width,int height) {
    width=max2(width,1); height=max2(height,1);
    if(width>=height) {
        s->w=min2(LONG_EDGE, (int)(240.0*width/height+.5)); s->h=240;
    } else {
        s->h=min2(LONG_EDGE, (int)(240.0*height/width+.5)); s->w=240;
    }
}
void focus(Scene *s,double t) {
    s->finish=s->finish>t ? 0 : t+FOCUS_SECONDS;
}
void interact(Scene *s,double t,int x,int y) {
    if(abs(x-s->catX)<32 && abs(y-s->catY)<42) s->heart=t+2;
    else if(s->w>=410) s->arrival=t+14;
    else s->heart=t+2;
}
int cadence(const Scene *s,double t) {
    return !s->still || s->heart>t || s->arrival>t ? 66 : 250;
}

static void landscape(Scene *s) {
    int w=s->w;
    int shift=clamp((420-w)/3,45);
    s->catX=w-108+shift; s->catY=185;
    for(int x=0;x<w;x++) {
        int fade=clamp((w*65-100*x)*256/(w*25),256);
        int src=LONG_EDGE-w+x-shift;
        for(int y=0;y<240;y++) {
            int shade=fade*(83+clamp(102-abs(y-106)*2,102))/256;
            s->pixels[y*w+x]=mix(palette[atlas[src][y]],0x060e32,shade);
        }
    }
}
static void portrait(Scene *s) {
    int top=s->h-240;
    s->catX=158; s->catY=169+top;
    for(int y=0;y<top;y++) {
        Color c=mix(0x050923,0x071b5e,clamp(256-(top-y)*2,256));
        box(s,0,y,240,1,c);
    }
    for(int y=0;y<240;y++)
        for(int x=0;x<240;x++) {
            Color c=palette[atlas[LONG_EDGE+y][x]];
            s->pixels[(y+top)*240+x]=mix(c,0x071b5e,clamp(236-y*20,236));
        }
    for(int i=0;i<top*2;i++) {
        unsigned n=hash(i);
        int x=n%240,y=(n>>12)%top;
        Color c=mix(s->pixels[y*240+x],0x86aeff,25+(n>>25));
        box(s,x,y,1,1,c);
    }
}

static void night(Scene *s,double t) {
    int vertical=s->h>s->w;
    int sky=vertical?s->h-190:68;
    for(int i=0;i<(vertical?s->h:s->w)/17;i++) {
        unsigned n=hash(i+500);
        int x=n%s->w,y=(n>>13)%sky;
        double a=sin(t*1.9+i*41.0);
        if(a>.15) {
            glow(s,x,y,5,(int)(a*41),ICE);
            if(a>.91) sparkle(s,x,y,2,0x95bcff);
            box(s,x,y,1,1,CREAM);
        }
    }
    double phase=fmod(t,17);
    if(phase<1.45) {
        unsigned n=hash((uint32_t)(t/17));
        int x0=vertical?175+n%60:s->w*2/3+n%(s->w/6);
        int y0=vertical ? n%(sky/2) : 4;
        for(int i=0;i<43;i++){
            int v=(int)(phase*120)-i;
            if(v<0) continue;
            int alpha=clamp((int)((1.45-phase)*460),245)*(43-i)/43;
            if(x0-v>=0 && y0+v/2<s->h) {
                Color *p=s->pixels+(y0+v/2)*s->w+x0-v;
                *p=mix(*p,CREAM,alpha);
            }
        }
    }
    // Ripples along the strip of reflected moonlight.
    int sea=vertical?s->h-135:118;
    int moon=vertical?65:s->catX-107;
    for(int i=0;i<95;i++) {
        unsigned n=hash(115+i);
        int y=sea+n%104;
        int x=moon+(int)((n>>10)%57)-28+(int)(3*sin(t*.8+i));
        double a=sin(i*3.7+t*2.7);
        if(a>.55 && x>=0 && x<s->w && y<s->h)
            box(s,x,y,1+i%6,1,mix(s->pixels[y*s->w+x],GOLD,(int)(135*a)));
    }
    for(int i=0;i<9;i++) {
        int x=s->catX+35+(int)(sin(.36*t+i*91)*47);
        int y=s->catY+10+(int)(sin(t*.52+i*19)*33);
        double a=sin(t*1.55+i*81);
        if(a>.3 && (abs(x-s->catX)>14 || y<s->catY-29)) {
            glow(s,x,y,4,(int)(a*58),GOLD);
            box(s,x,y,1,1,GOLD);
        }
    }
}

static void car(Scene *s,int x,int y,int first,int last) {
    box(s,x-2,y+13,69,3,0x060924);
    box(s,x,y+1,65,14,0x141941);
    box(s,x+1,y,63,1,0x8794d1);
    box(s,x+8,y-2,15,2,0x313661);
    box(s,x+41,y-2,14,2,0x313661);
    box(s,x+1,y+2,63,1,0x526599);
    box(s,x,y+10,65,2,0xd65551);
    for(int j=0;j<10;j++) {
        int p=x+3+j*6;
        box(s,p,y+4,4,5,j%3 ? GOLD:0xffa558);
        box(s,p,y+4,4,1,CREAM);
        if(j==1||j==8) box(s,p+1,y+6,2,3,0x804650);
    }
    for(int j=0;j<2;j++) {
        int p=x+13+j*36;
        box(s,p,y+3,6,12,0x363866);
        box(s,p+1,y+4,4,6,0xf7924d);
        box(s,p+2,y+4,1,6,0x823f48);
    }
    if(first) {
        box(s,x+63,y+4,2,5,ICE);
        glow(s,x+65,y+11,8,75,GOLD);
        box(s,x+63,y+10,3,2,CREAM);
    }
    if(last) box(s,x,y+11,2,2,0xff433b);
}
static void railway(Scene *s,double t,double now) {
    int w=s->w, end=s->catX-43;
    if(w<410) return;
    Color hill[56][300];
    // The train passes behind the hillside, not in front of the cat.
    for(int y=184;y<240;y++) {
        int edge=clamp((y-184)*5/2,139);
        memcpy(hill[y-184],s->pixels+w*y+end-edge,(w-end+edge)*sizeof(Color));
    }
    box(s,0,223,end,4,0x070d27);
    box(s,0,223,end,1,0x494f81);
    for(int x=0;x<end;x+=56) {
        box(s,x,227,12,13,0x070d27);
        for(int j=0;j<4;j++) box(s,x-8+2*j,227+j*2,28-4*j,2,0x070d27);
    }
    for(int x=0;x<end;x+=5) box(s,x,220,1,3,0x060b26);
    box(s,0,219,end,1,0x1b2553);
    double phase=s->arrival>now ? 14+now-s->arrival:fmod(t+6,60);
    if(phase<14) {
        int nose=(int)(phase*(end+223)/14);
        for(int i=0;i<3;i++) car(s,nose-65-i*68,203,i==0,i==2);
    }
    for(int y=184;y<240;y++) {
        int edge=clamp((y-184)*5/2,139);
        memcpy(s->pixels+w*y+end-edge,hill[y-184],(w-end+edge)*sizeof(Color));
    }
}

// Twelve-by-eighteen hand-cut numerals. Each hex digit encodes four pixels.
static const unsigned short numbers[10][18]={
 {0x3fc,0x7fe,0xfff,0xfff,0xf0f,0xf0f,0xf0f,0xf0f,0xf0f,0xf0f,0xf0f,0xf0f,0xf0f,0xf0f,0xfff,0xfff,0x7fe,0x3fc},
 {0x0f0,0x1f0,0x3f0,0x7f0,0x7f0,0x0f0,0x0f0,0x0f0,0x0f0,0x0f0,0x0f0,0x0f0,0x0f0,0x0f0,0x7fe,0x7fe,0x7fe,0x7fe},
 {0x3fc,0x7fe,0xfff,0xfff,0xf0f,0x00f,0x00f,0x01f,0x03e,0x07c,0x0f8,0x1f0,0x3e0,0x7c0,0xfff,0xfff,0xfff,0xfff},
 {0xffc,0xffe,0xfff,0xfff,0x00f,0x00f,0x00f,0x3fe,0x3fc,0x3fc,0x3fe,0x00f,0x00f,0x00f,0xfff,0xfff,0xffe,0xffc},
 {0x03e,0x07e,0x0fe,0x1fe,0x3de,0x79e,0xf1e,0xf1e,0xf1e,0xfff,0xfff,0xfff,0xfff,0x01e,0x01e,0x01e,0x01e,0x01e},
 {0xfff,0xfff,0xfff,0xfff,0xf00,0xf00,0xf00,0xffc,0xffe,0xfff,0xfff,0x00f,0x00f,0x00f,0xfff,0xfff,0xffe,0xffc},
 {0x3fc,0x7fc,0xffc,0xffc,0xf00,0xf00,0xf00,0xffc,0xffe,0xfff,0xfff,0xf0f,0xf0f,0xf0f,0xfff,0xfff,0x7fe,0x3fc},
 {0xfff,0xfff,0xfff,0xfff,0x00f,0x01f,0x01e,0x03e,0x03c,0x07c,0x078,0x0f8,0x0f0,0x1f0,0x1e0,0x1e0,0x1e0,0x1e0},
 {0x3fc,0x7fe,0xfff,0xfff,0xf0f,0xf0f,0xf0f,0x7fe,0x3fc,0x3fc,0x7fe,0xf0f,0xf0f,0xf0f,0xfff,0xfff,0x7fe,0x3fc},
 {0x3fc,0x7fe,0xfff,0xfff,0xf0f,0xf0f,0xf0f,0xfff,0xfff,0x7ff,0x3ff,0x00f,0x00f,0x00f,0x3ff,0x3ff,0x3fe,0x3fc}
};
static void digit(Scene *s,int x,int y,int n,int size,Color c) {
    int a=max2(1,size/2);
    for(int pass=0;pass<3;pass++)
        for(int j=0;j<18;j++) for(int i=0;i<12;i++)
            if(numbers[n][j]&(2048>>i)) {
                int u=x+i*size,v=y+j*size;
                if(pass==0) box(s,u-a,v-a,size+2*a,size+3*a+size,INK);
                if(pass==1) box(s,u,v+size,size,size,mix(c,0x573b81,139));
                if(pass==2) box(s,u,v,size,size,c);
            }
}
static void pair(Scene *s,int x,int y,int n,int size,Color c) {
    digit(s,x,y,n/10,size,c); digit(s,x+14*size,y,n%10,size,c);
}
static void colon(Scene *s,int x,int y,int size) {
    for(int i=0;i<2;i++) {
        int k=y+(3+8*i)*size;
        box(s,x-1,k-1,4*size+2,5*size+2,INK);
        box(s,x,k+size,4*size,4*size,0xb26b75);
        box(s,x,k,4*size,4*size,GOLD);
    }
}
static const char *days[7]={"SUN","MON","TUE","WED","THU","FRI","SAT"};
static const char chars[]="0123456789.ABDEFHIKMNORSTUWY:-";
static const unsigned char tiny[][7]={
 {14,17,17,17,17,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14},{0,0,0,0,0,0,4},{14,17,17,31,17,17,17},
 {30,17,17,30,17,17,30},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},
 {31,16,16,30,16,16,16},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
 {17,18,20,24,20,18,17},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},
 {14,17,17,17,17,17,14},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},
 {31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,21,21,21,10},
 {17,17,10,4,4,4,4},{0,4,4,0,4,4,0},{0,0,0,31,0,0,0}
};
static void label(Scene *s,int x,int y,int z,const char *str,Color c) {
    for(;*str;str++,x+=7*z) {
        const char *glyph=strchr(chars,*str);
        if(!glyph) continue;
        for(int j=0;j<7;j++) for(int i=0;i<5;i++)
            if(tiny[glyph-chars][j]&(16>>i)) {
                box(s,x+i*z,y+j*z+z,z,z,INK);
                box(s,x+i*z,y+j*z,z,z,c);
            }
    }
}
static void calendar(Scene *s,const struct tm *d,double t,int cx,int y,int size) {
    char str[40];
    int left=(int)ceil(s->finish-t);
    if(s->finish>0 && left>-30) {
        if(left>0) {
            snprintf(str,sizeof(str),"%02d:%02d",left/60,left%60);
            label(s,cx-16*size,y,size,str,CREAM);
            heart(s,cx-29*size,y,size,0xff7d97);
            box(s,cx-28*size,y+10*size,56*size,size,0x5b5789);
            box(s,cx-28*size,y+10*size,56*size*(FOCUS_SECONDS-left)/FOCUS_SECONDS,size,GOLD);
        } else {
            label(s,cx-34*size,y,size,"BREAK TIME",GOLD);
        }
    } else {
        snprintf(str,sizeof(str),"%04d.%02d.%02d",d->tm_year+1900,d->tm_mon+1,d->tm_mday);
        int x=cx-50*size;
        label(s,x,y,size,str,ICE);
        sparkle(s,x+74*size,y+3*size,2*size,GOLD);
        label(s,x+81*size,y,size,days[d->tm_wday],GOLD);
    }
}
static void clockface(Scene *s,const struct tm *d,double now) {
    int w=s->w,h=s->h;
    if(h<=w || h<420) {
        int vertical=h>w;
        int size=vertical?3: min2(6,max2(2,(w+72)/166));
        int sw=s->seconds && !vertical && w>500 ? max2(1,size*2/5):0;
        int cx=vertical?120:max2(30*size+16,w*27/100);
        int x=cx-30*size-15*sw;
        int y=vertical?max2(19,(h-240)/2-45):94-9*size;
        if(vertical && h<348) {
            for(int j=0;j<132;j++) for(int i=0;i<240;i++) {
                int k=j*240+i;
                s->pixels[k]=mix(s->pixels[k],INK,clamp(132-j,100));
            }
        }
        pair(s,x,y,d->tm_hour,size,CREAM);
        colon(s,x+28*size,y,size);
        pair(s,x+34*size,y,d->tm_min,size,CREAM);
        if(sw) pair(s,x+60*size+4*sw,y+18*(size-sw),d->tm_sec,sw,GOLD);
        int small=vertical?2:min2(3,max2(1,(size+1)/2));
        calendar(s,d,now,cx,y+18*size+min2(24,5*size+6),small);
    } else {
        int z=min2(7,(h-262)/46);
        int top=max2(14,(h-240-42*z-34)/2);
        pair(s,120-13*z,top,d->tm_hour,z,CREAM);
        pair(s,120-13*z,top+23*z,d->tm_min,z,ICE);
        int line=top+21*z;
        box(s,45,line,49,1,0x58669d);
        box(s,146,line,49,1,0x58669d);
        if(s->seconds) {
            char seconds[12];
            snprintf(seconds,sizeof(seconds),"%02d",d->tm_sec);
            label(s,108,line-7,2,seconds,GOLD);
        } else sparkle(s,120,line,5,GOLD);
        calendar(s,d,now,120,top+41*z+max2(15,z*4),2);
    }
}
void render(Scene *s,const struct tm *local,double now) {
    double t=s->still?5:now;
    if(s->h>s->w) portrait(s); else landscape(s);
    night(s,t);
    if(s->h==240) railway(s,t,now);
    clockface(s,local,now);
    if(s->heart>now || (s->finish>0 && now>=s->finish && now<s->finish+30)) {
        double a=s->heart>now?2-(s->heart-now):fmod(now-s->finish,2);
        int x=s->catX-8+(int)(3*sin(a*4)),y=s->catY-45-(int)(14*a);
        glow(s,x+8,y+6,15,48,0xff718d);
        heart(s,x,y,2,0xff7797);
    }
    if(s->dim) for(int i=0;i<s->w*s->h;i++)
        s->pixels[i]=mix(s->pixels[i],0,s->dim);
}

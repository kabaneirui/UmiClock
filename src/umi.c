#include "umi.h"
#include "panorama.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t Color;
enum { INK=0x0c123b, CREAM=0xfff7dc, GOLD=0xffcf79, ICE=0xbbe9ff };
const char *const theme_names[THEME_COUNT]={"星海月夜","橘子落日","翡翠极光","樱花微风","跟随本机时间"};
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

static enum Theme theme_at(enum Theme theme,int hour) {
    if(theme!=AUTOMATIC) return theme;
    if(hour<5) return AURORA;
    if(hour<16) return BLOSSOM;
    return hour<19?SUNSET:BLUE;
}
static Color tint(Color c,enum Theme theme) {
    // Preserve the lit windows and map the blue-hour shadows to each theme's ramp.
    static const Color ramps[][7]={
        {0},
        {0x160e25,0x3b1940,0x823251,0xce4b4c,0xff9452,0xffcf81,0xfff5cd},
        {0x030e22,0x092335,0x0e4755,0x146974,0x409f9d,0x85ecc5,0xedfff5},
        {0x1e1439,0x372153,0x63376f,0xa45a92,0xe994b4,0xffc9cd,0xfff3eb}
    };
    if(theme==BLUE || (c>>16)>(c&255)+18) return c;
    int v=clamp(((c>>16)+2*((c>>8)&255)+2*(c&255))*6/5,1535);
    return mix(ramps[theme][v/256],ramps[theme][1+v/256],v%256);
}
static void landscape(Scene *s,const Color *colors,enum Theme theme) {
    int w=s->w;
    Color shadow=tint(0x060e32,theme);
    int shift=clamp((420-w)/3,45);
    s->catX=w-108+shift; s->catY=185;
    for(int x=0;x<w;x++) {
        int fade=clamp((w*65-100*x)*256/(w*25),256);
        int src=LONG_EDGE-w+x-shift;
        for(int y=0;y<240;y++) {
            int shade=fade*(83+clamp(102-abs(y-106)*2,102))/256;
            s->pixels[y*w+x]=mix(colors[atlas[src][y]],shadow,shade);
        }
    }
    if(theme==SUNSET) {
        int x=s->catX-94;
        glow(s,x,34,53,100,0xff9555);
        glow(s,x,34,31,148,0xffcf79);
        for(int j=-19;j<=19;j++) {
            int span=(int)sqrt(400-j*j);
            box(s,x-span,34+j,span*2+1,1,mix(0xfff8cc,0xffbc73,(19+j)*5));
        }
    }
}
static void portrait(Scene *s,const Color *colors,enum Theme theme) {
    int top=s->h-240;
    s->catX=158; s->catY=169+top;
    Color edge=tint(0x071b5e,theme);
    for(int y=0;y<top;y++) {
        Color c=mix(tint(0x050923,theme),edge,clamp(256-(top-y)*2,256));
        box(s,0,y,240,1,c);
    }
    for(int y=0;y<240;y++)
        for(int x=0;x<240;x++) {
            Color c=colors[atlas[LONG_EDGE+y][x]];
            s->pixels[(y+top)*240+x]=mix(c,edge,clamp(236-y*20,236));
        }
    for(int i=0;i<top*2;i++) {
        unsigned n=hash(i);
        int x=n%240,y=(n>>12)%top;
        Color c=mix(s->pixels[y*240+x],0x86aeff,25+(n>>25));
        box(s,x,y,1,1,c);
    }
    if(theme==SUNSET) {
        glow(s,79,top+30,36,126,GOLD);
        for(int j=-16;j<=16;j++) {
            int span=(int)sqrt(289-j*j);
            box(s,79-span,top+30+j,span*2+1,1,CREAM);
        }
    }
}

static void night(Scene *s,double t,int clear) {
    int vertical=s->h>s->w;
    int sky=vertical?s->h-190:68;
    for(int i=0;clear && i<(vertical?s->h:s->w)/17;i++) {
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
    if(clear && phase<1.45) {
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
    for(int i=0;clear && i<9;i++) {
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

static void atmosphere(Scene *s,enum Theme theme,Conditions weather,double t) {
    int w=s->w,h=s->h;
    enum SkyKind sky=weather.sky;
    if(theme==AURORA) {
        for(int x=0;x<w;x++) {
            double u=x*.024+t*.24;
            int base=(int)(48+17*sin(u)+8*sin(2.6*u-t*.51));
            int strength=(int)(111+33*sin(u*1.6)+14*sin(x*.49+t*.44));
            for(int y=max2(0,base-62);y<base+10;y++) {
                int dist=base-y;
                int a=strength*(dist<0?10+dist:62-dist)/(dist<0?10:62);
                Color *p=&s->pixels[y*w+x];
                *p=mix(*p,mix(0x52ffc5,0x9780ff,clamp(dist*5,256)),a);
            }
        }
    }
    if(theme==BLOSSOM && sky<=CLOUDS) {
        for(int i=0;i<w*h/4200;i++) {
            unsigned n=hash(i+76);
            int x=(int)fmod(n%w+t*(10+i%12)+w+14*sin(t*.9+i),w);
            int y=(int)fmod((n>>12)%h+t*(9+i%9),h);
            int r=1+i%3;
            box(s,x,y,r+1,r,0xffb0d1);
            box(s,x+(sin(t*2+i)>0?r:-1),y-1,r,1,0xffe4dd);
        }
    }
    if(sky<=CLEAR) return;
    int haze=sky==FOG?138:sky==SNOW?76:sky==CLOUDS?42:96;
    Color shade=sky==SNOW?0x9ebbd2:sky==FOG?0xadb3c4:0x1a2340;
    for(int y=0;y<h;y++) {
        int horizon=h==240?108:h-140;
        int band=sky==FOG ? clamp(58-abs(y-horizon),58):0;
        int a=haze*(h-y/2)/h+band;
        for(int x=0;x<w;x++) {
            Color *p=s->pixels+y*w+x;
            *p=mix(*p,shade,a);
        }
    }
    if(sky==CLOUDS || sky==FOG || sky==STORM) {
        for(int i=0;i<w/30+7;i++) {
            unsigned n=hash(i+103);
            int x=(int)fmod(n%w+t*(2+i%5),w+160)-80;
            int y=sky==FOG?h-158+(int)(n%105):10+(int)(n%68);
            int span=17+(int)(n%50);
            for(int j=-6;j<7;j++) {
                int half=span*(7-abs(j))/7;
                for(int k=max2(0,x-half);k<min2(w,x+half);k++) {
                    Color *p=s->pixels+(y+j)*w+k;
                    *p=mix(*p,sky==STORM?INK:0xd7dbf4,(7-abs(j))*7);
                }
            }
        }
    }
    if(sky==SNOW) {
        for(int i=0;i<w*h/(weather.heavy?490:890);i++) {
            unsigned n=hash(i+9);
            int layer=i%5;
            int x=(int)fmod(n%w+w+t*(6+layer)+sin(t*.85+i)*(5+layer),w);
            int y=(int)fmod((n>>12)%h+t*(13+layer*6+n%7),h);
            if(i%21==0) sparkle(s,x,y,2,0xeafaff);
            else box(s,x,y,1+layer/3,1+layer/3,layer<2?0xb1cadf:0xf4fbff);
        }
        if(w>=410) box(s,0,218,s->catX-137,2,0xcbdff3);
    }
    if(sky==RAIN || sky==STORM) {
        for(int i=0;i<w*h/(weather.heavy?570:1100);i++) {
            unsigned n=hash(i+261);
            double distance=t*(136+n%100);
            int x=(int)fmod(n%w+distance*.25,w);
            int y=(int)fmod((n>>12)%h+distance,h);
            for(int j=0;j<5+i%7 && y+j<h && x+j/4<w;j++) {
                Color *p=s->pixels+(y+j)*w+x+j/4;
                *p=mix(*p,ICE,52+8*j);
            }
        }
        if(sky==STORM) {
            double pulse=fmod(t,11);
            if(pulse<1.6) {
                int x=w*2/3;
                glow(s,x,14,100,(int)(93*sin(pulse*1.96)),0xc7caff);
            }
        }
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
static const char chars[]="0123456789.ABDEFHIKMNORSTUWY:-C*GP%";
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
 {17,17,10,4,4,4,4},{0,4,4,0,4,4,0},{0,0,0,31,0,0,0},
 {15,16,16,16,16,16,15},{14,10,14,0,0,0,0},{14,17,16,23,17,17,15},
 {30,17,17,30,16,16,16},{25,26,2,4,8,11,19}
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
static void icon(Scene *s,int x,int y,int z,Conditions c) {
    // Draw pixel sprites centered at x,y, keeping their silhouettes legible on bright skies.
    if(c.sky==CLEAR || c.sky==CLOUDS) {
        int sx=x-(c.sky==CLOUDS?4*z:0),sy=y-(c.sky==CLOUDS?3*z:0);
        glow(s,sx,sy,9*z,65,GOLD);
        for(int j=-7;j<=7;j++) for(int i=-7;i<=7;i++) {
            int dist=i*i+j*j;
            if(dist<=17 || (c.daylight && dist>=32 && dist<=52 &&
               (abs(i)==abs(j) || !i || !j))) {
                if(!c.daylight && (i-2)*(i-2)+(j+2)*(j+2)<=13) continue;
                box(s,sx+i*z,sy+j*z,z,z,j<2?0xffe99d:GOLD);
            }
        }
        if(c.sky==CLEAR) return;
    }
    int yy=y+(c.sky==CLOUDS?3:-1)*z;
    static const int spans[][2]={{-3,2},{-4,3},{-5,4},{-7,6},{-8,7},{-9,8},{-9,8},{-9,8},{-8,7}};
    for(int i=0;i<9;i++) {
        int l=spans[i][0],r=spans[i][1];
        box(s,x+l*z-1,yy+(i-6)*z,(r-l+1)*z+2,z+2,INK);
        box(s,x+l*z,yy+(i-6)*z,(r-l+1)*z,z,i<6?0xf2f7ff:0xb8d6f6);
    }
    if(c.sky==FOG) {
        box(s,x-8*z,yy+4*z,14*z,z,ICE);
        box(s,x-5*z,yy+6*z,13*z,z,ICE);
    }
    for(int i=-1;i<=1;i++) {
        int p=x+6*z*i;
        if(c.sky==SNOW) sparkle(s,p,yy+6*z,z+1,CREAM);
        if(c.sky==RAIN || c.sky==STORM) {
            box(s,p,yy+4*z,z,2*z,ICE); box(s,p-z,yy+6*z,z,2*z,ICE);
        }
    }
    if(c.sky==STORM) {
        box(s,x,yy+2*z,3*z,3*z,GOLD);
        box(s,x-2*z,yy+5*z,5*z,2*z,GOLD);
        box(s,x-2*z,yy+7*z,2*z,3*z,GOLD);
    }
}
static void weather_display(Scene *s,Conditions c,int demo,double now) {
    if(!c.sky) return;
    int w=s->w,h=s->h;
    int stack=w>=520 || h>=800;
    int z=stack?3:2;
    int x=stack?(w>h?w*61/100:120):h>=680?84:32;
    int y=w>=520?83:h>=800?(h-240-42*7-34)/4-14:
          h>=680?(h-568)/4:h>240?h-31:27;
    if(w>=520 && w<650) x=max2(x,364);
    if(h>240 && h<680) glow(s,65,y,63,118,INK);
    icon(s,x,y,z,c);
    if(demo) return;
    char text[16];
    snprintf(text,sizeof(text),"%d*C",c.degrees);
    int left=stack?x-((int)strlen(text)*7-2)*z/2:x+27;
    int top=stack?y+35:y-7;
    label(s,left+1,top+1,z,text,INK);
    label(s,left,top,z,text,now-s->weather.updated>1020?0xb4baca:CREAM);
    if(s->weather.result!=FETCH_OK) box(s,left-6,top+3*z,3,3,GOLD);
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
static int clockface(Scene *s,const struct tm *d,double now) {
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
        int calendarY=y+18*size+min2(24,5*size+6);
        calendar(s,d,now,cx,calendarY,small);
        return calendarY+12*small;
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
        int calendarY=top+41*z+max2(15,z*4);
        calendar(s,d,now,120,calendarY,2);
        return calendarY+24;
    }
}
static void performance_display(Scene *s,int clockBottom,enum Theme theme) {
    enum { WIDTH=206, CELL=68 };
    int vertical=s->h>s->w;
    int z=s->w<400 && s->h<348?1:2;
    int height=21+8*z;
    int x=vertical?(s->w-WIDTH)/2:s->w-WIDTH-12;
    int y=vertical?clockBottom+8:(s->w<400?43:12);
    Color edge=tint(0x58669d,theme), backdrop=tint(INK,theme);
    for(int j=y;j<y+height;j++) for(int i=x;i<x+WIDTH;i++) {
        Color *p=&s->pixels[j*s->w+i];
        if((i==x || i==x+WIDTH-1) && (j==y || j==y+height-1)) continue;
        *p=mix(*p,(j==y || j==y+height-1 || i==x || i==x+WIDTH-1)?edge:backdrop,218);
    }
    const char *names[]={"FPS","CPU","GPU"};
    const int values[]={s->performance.fps,s->performance.cpu,s->performance.gpu};
    for(int i=0;i<3;i++) {
        int cx=x+1+i*CELL+CELL/2;
        if(i) box(s,x+1+i*CELL,y+5,1,height-10,edge);
        label(s,cx-10,y+5,1,names[i],i==0?GOLD:ICE);
        char text[8]="--";
        if(values[i]>=0) snprintf(text,sizeof(text),"%d%s",min2(values[i],i?100:9999),i?"%":"");
        label(s,cx-((int)strlen(text)*7-2)*z/2,y+16,z,text,values[i]>=0?CREAM:0xb4baca);
    }
}
void render(Scene *s,const struct tm *local,double now) {
    double t=s->still?5:now;
    enum Theme theme=theme_at(s->theme,local->tm_hour);
    Color colors[256];
    for(int i=0;i<256;i++) colors[i]=tint(palette[i],theme);
    int demo=s->previewUntil>now && s->preview!=UNKNOWN;
    Conditions c=demo?(Conditions){.sky=s->preview,.heavy=1,.daylight=1}:s->weather.current;
    Conditions effect=(!demo && s->effectsOff)?(Conditions){0}:c;
    if(s->h>s->w) portrait(s,colors,theme); else landscape(s,colors,theme);
    night(s,t,effect.sky<=CLEAR && theme!=SUNSET);
    if(s->h==240) railway(s,t,now);
    atmosphere(s,theme,effect,t);
    int clockBottom=clockface(s,local,now);
    weather_display(s,c,demo,now);
    if(s->showPerformance) performance_display(s,clockBottom,theme);
    if(s->heart>now || (s->finish>0 && now>=s->finish && now<s->finish+30)) {
        double a=s->heart>now?2-(s->heart-now):fmod(now-s->finish,2);
        int x=s->catX-8+(int)(3*sin(a*4)),y=s->catY-45-(int)(14*a);
        glow(s,x+8,y+6,15,48,0xff718d);
        heart(s,x,y,2,0xff7797);
    }
    if(s->dim) for(int i=0;i<s->w*s->h;i++)
        s->pixels[i]=mix(s->pixels[i],0,s->dim);
}

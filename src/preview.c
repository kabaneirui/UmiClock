#include "umi.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
static Scene s;
int main(int argc,char **argv) {
    struct tm fixed={.tm_year=126,.tm_mon=11,.tm_mday=18,.tm_wday=5,
                     .tm_hour=21,.tm_min=36,.tm_sec=8};
    s.seconds=1;
    if(argc==1) {
        for(int i=1;i<2100;i+=3) for(int j=0;j<2;j++) {
            viewport(&s,j?240:i,j?i:240);
            assert(s.w*s.h<=LONG_EDGE*SHORT_EDGE);
            fixed.tm_hour=i%24; fixed.tm_min=i%60;
            fixed.tm_sec=(i*7)%60; fixed.tm_wday=i%7;
            render(&s,&fixed,i*.09);
            interact(&s,i*.09,s.catX,s.catY);
            if(i%19==0) focus(&s,i*.09);
        }
        puts("render checks passed");
        return 0;
    }
    viewport(&s,atoi(argv[1]),atoi(argv[2]));
    double now=atof(argv[3]);
    if(argc>4) interact(&s,now-.5, s.h>240?158:s.w-108,0);
    if(argc>5) focus(&s,now-420);
    render(&s,&fixed,now);
    printf("P6\n%d %d\n255\n",s.w,s.h);
    for(int i=0;i<s.w*s.h;i++) {
        putchar((s.pixels[i]>>16)&255);
        putchar((s.pixels[i]>>8)&255);
        putchar(s.pixels[i]&255);
    }
    return 0;
}

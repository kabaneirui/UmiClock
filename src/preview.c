#include "umi.h"
#include "rtss.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
static Scene s;
static const char *response;
static int fake(const char *host,const char *path,char *body) {
    if(!strcmp(host,"geocoding-api.open-meteo.com")) {
        assert(strstr(path,"name=%E6%9D%AD%E5%B7%9E&"));
        strcpy(body,"{\"results\":[{\"latitude\":30.2,\"longitude\":120.17}]}");
        return 1;
    }
    assert(strstr(path,"latitude=30.20000&longitude=120.17000"));
    if(!response) return 0;
    strcpy(body,response);
    return 1;
}
static void check_weather(void) {
    Weather w={0};
    Forecast job;
    assert(!weather_start(&w,0,&job));
    weather_set(&w," 杭州市 ");
    assert(weather_start(&w,1,&job) && !weather_start(&w,2,&job));
    response="{\"current_units\":{\"temperature_2m\":\"°C\"},\"current\":"
             "{\"temperature_2m\":-4.8,\"weather_code\":75,\"is_day\":0}}";
    weather_fetch(&job,fake);
    weather_accept(&w,3,&job);
    assert(w.current.sky==SNOW && w.current.heavy && w.current.degrees==-5);
    assert(!weather_start(&w,902,&job) && weather_start(&w,903,&job));
    response=NULL;
    weather_fetch(&job,fake);
    weather_accept(&w,904,&job);
    assert(w.result==UNAVAILABLE && w.current.sky==SNOW);
    assert(weather_start(&w,3604,&job) && !w.current.sky);
    weather_set(&w,"30.2,120.17");
    weather_accept(&w,3605,&job);
    assert(w.location.resolved && !w.current.sky && !w.next);
    const int codes[]={0,2,45,61,85,95,44};
    for(int i=0;i<7;i++) {
        char sample[160];
        snprintf(sample,sizeof(sample),"{\"current\":{\"weather_code\":%d,"
            "\"is_day\":1,\"temperature_2m\":13.2}}",codes[i]);
        response=sample;
        assert(weather_start(&w,5000+i*1000,&job));
        weather_fetch(&job,fake);
        assert(job.reading.sky==(enum SkyKind)((i+1)%SKY_COUNT));
        weather_accept(&w,5000+i*1000,&job);
    }
    assert(job.result==UNAVAILABLE);
    response="{\"current\":{\"temperature_2m\":null,\"weather_code\":0,\"is_day\":1}}";
    assert(weather_start(&w,12000,&job));
    weather_fetch(&job,fake);
    assert(job.result==UNAVAILABLE);
    weather_set(&w,"");
    assert(!weather_start(&w,99999,&job) && !w.current.sky);
}
static void check_rtss(void) {
    uint32_t view[168]={0x52545353,0x00020016,320,32,2};
    uint32_t *other=view+8,*game=view+88;
    RtssTracker tracker={0};
    other[0]=11; other[67]=800; other[68]=1800; other[69]=30;
    game[0]=22; game[67]=800; game[68]=1800; game[69]=144;
    assert(rtss_fps(&tracker,view,sizeof(view),22,0)==-1);
    game[67]=1800; game[68]=2800;
    assert(rtss_fps(&tracker,view,sizeof(view),22,1000)==144);
    assert(rtss_fps(&tracker,view,sizeof(view),22,2000)==144);
    assert(rtss_fps(&tracker,view,sizeof(view),22,4001)==-1);
    assert(rtss_fps(&tracker,view,sizeof(view),11,5000)==-1);
    other[67]=1800; other[68]=2800;
    assert(rtss_fps(&tracker,view,sizeof(view),11,6000)==30);
    assert(rtss_fps(&tracker,view,sizeof(view),23,7000)==-1);
    assert(rtss_fps(&tracker,view,sizeof(view),22,8000)==-1);
    game[67]=UINT32_MAX-499; game[68]=500; game[69]=165;
    assert(rtss_fps(&tracker,view,sizeof(view),22,9000)==165);
    assert(rtss_fps(&tracker,view,sizeof(view)-1,22,10000)==-1 && !tracker.pid);
    game[67]=500;
    assert(rtss_fps(&tracker,view,sizeof(view),22,11000)==-1 && !tracker.pid);
    view[2]=319;
    assert(rtss_fps(&tracker,view,sizeof(view),11,12000)==-1 && !tracker.pid);
    view[2]=320; view[3]=UINT32_MAX-3;
    assert(rtss_fps(&tracker,view,sizeof(view),11,13000)==-1 && !tracker.pid);
    view[3]=32; view[0]=0xdead;
    assert(rtss_fps(&tracker,view,sizeof(view),11,14000)==-1 && !tracker.pid);
}
int main(int argc,char **argv) {
    struct tm fixed={.tm_year=126,.tm_mon=11,.tm_mday=18,.tm_wday=5,
                     .tm_hour=21,.tm_min=36,.tm_sec=8};
    s.seconds=1;
    if(argc==1) {
        check_weather();
        check_rtss();
        viewport(&s,960,240);
        render(&s,&fixed,1);
        static uint32_t baseline[960*240];
        memcpy(baseline,s.pixels,sizeof(baseline));
        s.preview=SNOW; s.previewUntil=31;
        render(&s,&fixed,1);
        assert(memcmp(baseline,s.pixels,sizeof(baseline)));
        render(&s,&fixed,32);
        memcpy(baseline,s.pixels,sizeof(baseline));
        s.preview=UNKNOWN;
        render(&s,&fixed,32);
        assert(!memcmp(baseline,s.pixels,sizeof(baseline)));
        s.performance=(Performance){144,36,99};
        render(&s,&fixed,32);
        assert(!memcmp(baseline,s.pixels,sizeof(baseline)));
        s.showPerformance=1;
        render(&s,&fixed,32);
        assert(memcmp(baseline,s.pixels,sizeof(baseline)));
        memcpy(baseline,s.pixels,sizeof(baseline));
        s.performance=(Performance){-1,-1,-1};
        render(&s,&fixed,32);
        assert(memcmp(baseline,s.pixels,sizeof(baseline)));
        for(int i=1;i<2100;i+=3) for(int j=0;j<2;j++) {
            viewport(&s,j?240:i,j?i:240);
            assert(s.w*s.h<=LONG_EDGE*SHORT_EDGE);
            fixed.tm_hour=i%24; fixed.tm_min=i%60;
            fixed.tm_sec=(i*7)%60; fixed.tm_wday=i%7;
            s.theme=i%THEME_COUNT;
            s.performance=(Performance){i%2?165:-1,i%101,(i*9)%101};
            s.weather.current=(Conditions){i%SKY_COUNT,i%80-40,i%2,1};
            render(&s,&fixed,i*.09);
            interact(&s,i*.09,s.catX,s.catY);
            if(i%19==0) focus(&s,i*.09);
        }
        puts("render checks passed");
        return 0;
    }
    viewport(&s,atoi(argv[1]),atoi(argv[2]));
    double now=atof(argv[3]);
    if(argc>4) s.theme=(unsigned)atoi(argv[4])%THEME_COUNT;
    if(argc>5) s.weather.current=(Conditions){(unsigned)atoi(argv[5])%SKY_COUNT,
                                             argc>6?atoi(argv[6]):-3,1,1};
    if(argc>7) focus(&s,now-420);
    render(&s,&fixed,now);
    printf("P6\n%d %d\n255\n",s.w,s.h);
    for(int i=0;i<s.w*s.h;i++) {
        putchar((s.pixels[i]>>16)&255);
        putchar((s.pixels[i]>>8)&255);
        putchar(s.pixels[i]&255);
    }
    return 0;
}

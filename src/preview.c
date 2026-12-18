#include "umi.h"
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
int main(int argc,char **argv) {
    struct tm fixed={.tm_year=126,.tm_mon=11,.tm_mday=18,.tm_wday=5,
                     .tm_hour=21,.tm_min=36,.tm_sec=8};
    s.seconds=1;
    if(argc==1) {
        check_weather();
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
        for(int i=1;i<2100;i+=3) for(int j=0;j<2;j++) {
            viewport(&s,j?240:i,j?i:240);
            assert(s.w*s.h<=LONG_EDGE*SHORT_EDGE);
            fixed.tm_hour=i%24; fixed.tm_min=i%60;
            fixed.tm_sec=(i*7)%60; fixed.tm_wday=i%7;
            s.theme=i%THEME_COUNT;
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

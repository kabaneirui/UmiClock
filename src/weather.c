#include "weather.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const sky_names[SKY_COUNT]={"无数据","晴","多云","雾","雨","雪","雷雨"};

static const char *skip(const char *p) {
    while(isspace((unsigned char)*p)) p++;
    return p;
}
void weather_set(Weather *w,const char *place) {
    Location loc={0};
    place=skip(place);
    size_t len=strlen(place);
    while(len && isspace((unsigned char)place[len-1])) len--;
    if(len<sizeof(loc.place)) memcpy(loc.place,place,len);
    // Open-Meteo often indexes 杭州 but not 杭州市.
    if(len>=9 && len<sizeof(loc.place) && !strcmp(loc.place+len-3,"市"))
        loc.place[len-3]=0;
    char *sep,*end;
    double lat=strtod(loc.place,&sep);
    if(sep!=loc.place && *skip(sep)==',') {
        const char *p=skip(sep)+1;
        double lon=strtod(p,&end);
        if(end!=p && !*skip(end) && fabs(lat)<=90 && fabs(lon)<=180) {
            loc.lat=lat; loc.lon=lon; loc.resolved=1;
        }
    }
    *w=(Weather){.location=loc,.revision=w->revision+1};
}
int weather_start(Weather *w,double now,Forecast *job) {
    if(!w->location.place[0]) return 0;
    if(now-w->updated>=3600) w->current=(Conditions){0};
    if(w->busy || now<w->next) return 0;
    *job=(Forecast){.revision=w->revision,.location=w->location,.result=UNAVAILABLE};
    w->busy=1;
    return 1;
}
void weather_accept(Weather *w,double now,const Forecast *job) {
    if(job->revision!=w->revision) return;
    w->busy=0;
    w->location=job->location;
    w->result=job->result;
    w->next=now+(job->result==FETCH_OK?900:job->result==CITY_MISSING?3600:180);
    if(job->result==FETCH_OK) {
        w->current=job->reading;
        w->updated=now;
    }
}
void weather_status(const Weather *w,char text[STATUS_SIZE]) {
    const char *place=w->location.place;
    const Conditions *c=&w->current;
    if(!*place) snprintf(text,STATUS_SIZE,"未设置城市 · 离线");
    else if(c->sky)
        snprintf(text,STATUS_SIZE,"%s · %s %d°C%s",place,sky_names[c->sky],c->degrees,
            w->busy?" · 刷新中":w->result!=FETCH_OK?" · 上次数据":"");
    else snprintf(text,STATUS_SIZE,"%s · %s",place,w->busy?"更新中…":
        w->result==CITY_MISSING?"未找到，请试拼音或经纬度":"天气暂不可用");
}

// Read only the flat result/current objects from the two Open-Meteo responses.
static const char *value(const char *json,const char *key) {
    const char *p=strstr(json,key);
    if(!p) return NULL;
    p=skip(p+strlen(key));
    return *p==':'?skip(p+1):NULL;
}
static int object(char *json,const char *key,int array,char **fields) {
    const char *p=value(json,key);
    if(!p) return 0;
    if(array && *p=='[') p=skip(p+1);
    if(*p!='{') return 0;
    char *end=strchr(p,'}');
    if(!end) return 0;
    *end=0;
    *fields=(char *)p+1;
    return 1;
}
static int number(const char *fields,const char *key,double *out) {
    const char *p=value(fields,key);
    if(!p || (!isdigit((unsigned char)*p) && *p!='-')) return 0;
    char *end;
    *out=strtod(p,&end);
    return end!=p && isfinite(*out) && (!*skip(end) || *skip(end)==',');
}
static enum SkyKind kind(int code) {
    switch(code) {
        case 0: case 1: return CLEAR;
        case 2: case 3: return CLOUDS;
        case 45: case 48: return FOG;
        case 51: case 53: case 55: case 56: case 57:
        case 61: case 63: case 65: case 66: case 67:
        case 80: case 81: case 82: return RAIN;
        case 71: case 73: case 75: case 77: case 85: case 86: return SNOW;
        case 95: case 96: case 99: return STORM;
        default: return UNKNOWN;
    }
}
void weather_fetch(Forecast *job,GetJSON get) {
    char path[768],body[RESPONSE_SIZE],*fields;
    Location *loc=&job->location;
    if(!loc->resolved) {
        char encoded[3*PLACE_SIZE];
        for(size_t i=0;i<strlen(loc->place);i++)
            snprintf(encoded+3*i,4,"%%%02X",(unsigned char)loc->place[i]);
        snprintf(path,sizeof(path),"/v1/search?name=%s&count=1&language=zh",encoded);
        if(!get("geocoding-api.open-meteo.com",path,body)) return;
        if(!object(body,"\"results\"",1,&fields)) {
            job->result=CITY_MISSING;
            return;
        }
        if(!number(fields,"\"latitude\"",&loc->lat) || fabs(loc->lat)>90 ||
           !number(fields,"\"longitude\"",&loc->lon) || fabs(loc->lon)>180) return;
        loc->resolved=1;
    }
    snprintf(path,sizeof(path),"/v1/forecast?latitude=%.5f&longitude=%.5f"
             "&current=temperature_2m,weather_code,is_day",loc->lat,loc->lon);
    if(!get("api.open-meteo.com",path,body) || !object(body,"\"current\"",0,&fields)) return;
    double temp,code,day;
    if(!number(fields,"\"temperature_2m\"",&temp) || fabs(temp)>100 ||
       !number(fields,"\"weather_code\"",&code) || code<0 || code>99 || code!=floor(code) ||
       !number(fields,"\"is_day\"",&day) || (day!=0 && day!=1)) return;
    enum SkyKind sky=kind((int)code);
    if(sky==UNKNOWN) return;
    job->reading=(Conditions){sky,(int)round(temp),(int)day,
        code==65 || code==67 || code==75 || code==82 || code==86 || sky==STORM};
    job->result=FETCH_OK;
}

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include "perf_win.h"
#include <pdh.h>
#include <pdhmsg.h>
#include <math.h>
#include <stdlib.h>
#include <wchar.h>
#include "rtss.h"

static HANDLE stop;
static UINT_PTR session;

typedef struct {
    PDH_HQUERY query;
    PDH_HCOUNTER cpu,gpu;
    PDH_FMT_COUNTERVALUE_ITEM_W *items;
    DWORD bytes;
} Counters;
typedef struct { HWND win; HANDLE stop; UINT_PTR session; } Monitor;

static void open_counters(Counters *c) {
    if(PdhOpenQueryW(NULL,0,&c->query)!=ERROR_SUCCESS) return;
    if(PdhAddEnglishCounterW(c->query,L"\\Processor Information(_Total)\\% Processor Time",
                             0,&c->cpu)!=ERROR_SUCCESS) c->cpu=NULL;
    if(PdhAddEnglishCounterW(c->query,L"\\GPU Engine(*)\\Utilization Percentage",
                             0,&c->gpu)!=ERROR_SUCCESS) c->gpu=NULL;
}
static int valid(PDH_FMT_COUNTERVALUE value) {
    return (value.CStatus==PDH_CSTATUS_VALID_DATA || value.CStatus==PDH_CSTATUS_NEW_DATA)
        && isfinite(value.doubleValue) && value.doubleValue>=0;
}
static int percent(double value) { return value>=100?100:(int)(value+.5); }
static int compare_engine(const void *a,const void *b) {
    const PDH_FMT_COUNTERVALUE_ITEM_W *left=a,*right=b;
    return wcscmp(left->szName,right->szName);
}
static int gpu_usage(Counters *c) {
    DWORD bytes=0,count=0;
    if(PdhGetFormattedCounterArrayW(c->gpu,PDH_FMT_DOUBLE,&bytes,&count,NULL)!=(PDH_STATUS)PDH_MORE_DATA
       || !bytes) return -1;
    if(bytes>c->bytes) {
        void *items=realloc(c->items,bytes);
        if(!items) return -1;
        c->items=items; c->bytes=bytes;
    }
    bytes=c->bytes;
    if(PdhGetFormattedCounterArrayW(c->gpu,PDH_FMT_DOUBLE,&bytes,&count,c->items)!=ERROR_SUCCESS)
        return -1;
    // Instances are pid_<pid>_luid_<adapter>_phys_<gpu>_eng_<engine>_engtype_<type>.
    // Add each process's contribution on the same engine, then take the busiest engine.
    DWORD used=0;
    for(DWORD i=0;i<count;i++) {
        PDH_FMT_COUNTERVALUE_ITEM_W item=c->items[i];
        if(!valid(item.FmtValue) || wcsncmp(item.szName,L"pid_",4)) continue;
        item.szName=wcsstr(item.szName+4,L"_luid_");
        if(item.szName) c->items[used++]=item;
    }
    if(!used) return -1;
    qsort(c->items,used,sizeof(*c->items),compare_engine);
    double peak=0,total=0;
    for(DWORD i=0;i<used;i++) {
        if(i && compare_engine(&c->items[i-1],&c->items[i])) total=0;
        total+=c->items[i].FmtValue.doubleValue;
        if(total>peak) peak=total;
    }
    return percent(peak);
}
static int game_fps(RtssTracker *tracker) {
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    HANDLE mapping=pid && pid!=GetCurrentProcessId()?
        OpenFileMappingW(FILE_MAP_READ,FALSE,L"RTSSSharedMemoryV2"):NULL;
    const volatile uint32_t *view=mapping?MapViewOfFile(mapping,FILE_MAP_READ,0,0,0):NULL;
    MEMORY_BASIC_INFORMATION info;
    size_t size=view && VirtualQuery((const void *)view,&info,sizeof(info))?info.RegionSize:0;
    int fps=rtss_fps(tracker,view,size,pid,GetTickCount64());
    if(view) UnmapViewOfFile((const void *)view);
    if(mapping) CloseHandle(mapping);
    return fps;
}
static DWORD WINAPI monitor(void *arg) {
    Monitor job=*(Monitor *)arg;
    free(arg);
    Counters c={0};
    RtssTracker tracker={0};
    if(WaitForSingleObject(job.stop,0)==WAIT_TIMEOUT) open_counters(&c);
    while(WaitForSingleObject(job.stop,0)==WAIT_TIMEOUT) {
        Performance p={.fps=game_fps(&tracker),.cpu=-1,.gpu=-1};
        if(c.query && PdhCollectQueryData(c.query)==ERROR_SUCCESS) {
            PDH_FMT_COUNTERVALUE cpu;
            if(c.cpu && PdhGetFormattedCounterValue(c.cpu,PDH_FMT_DOUBLE,NULL,&cpu)==ERROR_SUCCESS
               && valid(cpu)) p.cpu=percent(cpu.doubleValue);
            if(c.gpu) p.gpu=gpu_usage(&c);
        }
        // Encode -1 as zero in each field, so queued messages don't own any memory.
        LPARAM packed=MAKELPARAM(p.fps+1,MAKEWORD(p.cpu+1,p.gpu+1));
        PostMessageW(job.win,PERFORMANCE_DONE,job.session,packed);
        if(WaitForSingleObject(job.stop,1000)!=WAIT_TIMEOUT) break;
    }
    if(c.query) PdhCloseQuery(c.query);
    free(c.items);
    CloseHandle(job.stop);
    return 0;
}
void performance_set(HWND win,int enabled) {
    ++session;
    if(stop) { SetEvent(stop); CloseHandle(stop); stop=NULL; }
    if(!enabled) return;
    HANDLE signal=CreateEventW(NULL,TRUE,FALSE,NULL), workerStop;
    if(!signal) return;
    HANDLE process=GetCurrentProcess();
    if(!DuplicateHandle(process,signal,process,&workerStop,0,FALSE,DUPLICATE_SAME_ACCESS)) {
        CloseHandle(signal); return;
    }
    Monitor *job=malloc(sizeof(*job));
    if(job) {
        *job=(Monitor){win,workerStop,session};
        HANDLE thread=CreateThread(NULL,0,monitor,job,0,NULL);
        if(thread) { CloseHandle(thread); stop=signal; return; }
        free(job);
    }
    CloseHandle(workerStop);
    CloseHandle(signal);
}
int performance_read(WPARAM id,LPARAM packed,Performance *result) {
    if(id!=session) return 0;
    *result=(Performance){LOWORD(packed)-1,LOBYTE(HIWORD(packed))-1,HIBYTE(HIWORD(packed))-1};
    return 1;
}

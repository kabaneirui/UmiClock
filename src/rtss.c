#include "rtss.h"

// The fixed prefixes of RTSS_SHARED_MEMORY and its APP_ENTRY from the RTSS SDK.
// Use the advertised offset and stride; newer RTSS versions append extra fields.
enum { SIGNATURE=0x52545353, HEADER_SIZE=8*4, ENTRY_SIZE=71*4,
       FRAME_START=67, FRAME_END=68, FRAMES=69 };

static int read_fps(const volatile uint32_t *view,size_t size,uint32_t pid,uint32_t *stamp) {
    if(!view || !pid || size<HEADER_SIZE || view[0]!=SIGNATURE || (view[1]>>16)!=2) return -1;
    uint32_t stride=view[2], offset=view[3], count=view[4];
    if(offset<HEADER_SIZE || (offset|stride)%4 || stride<ENTRY_SIZE || offset>size
       || count>(size-offset)/stride) return -1;
    const volatile uint32_t *entry=view+offset/4;
    for(uint32_t i=0;i<count;i++,entry+=stride/4) {
        if(entry[0]!=pid) continue;
        uint32_t end=entry[FRAME_END], start=entry[FRAME_START], frames=entry[FRAMES];
        if(entry[FRAME_END]!=end || entry[0]!=pid) continue;
        uint32_t duration=end-start;  // Unsigned to account for a wrap of RTSS's timer.
        if(!start || !duration || !frames) continue;
        uint64_t fps=((uint64_t)frames*1000+duration/2)/duration;
        *stamp=end;
        return fps<=9999?(int)fps:-1;
    }
    return -1;
}

int rtss_fps(RtssTracker *tracker,const volatile uint32_t *view,size_t size,uint32_t pid,uint64_t now) {
    uint32_t stamp=0;
    int fps=read_fps(view,size,pid,&stamp);
    if(fps<0) { *tracker=(RtssTracker){0}; return -1; }
    // Don't assume RTSS uses the same timer epoch as this process. Require the
    // sample to advance, and stop displaying it when the game stops rendering.
    if(tracker->pid!=pid) { *tracker=(RtssTracker){.pid=pid,.stamp=stamp}; return -1; }
    if(tracker->stamp!=stamp) {
        tracker->stamp=stamp; tracker->changed=now; tracker->live=1;
    }
    return tracker->live && now-tracker->changed<=3000?fps:-1;
}

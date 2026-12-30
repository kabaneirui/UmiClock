#ifndef UMI_RTSS_H
#define UMI_RTSS_H
#include <stddef.h>
#include <stdint.h>

typedef struct { uint32_t pid, stamp; uint64_t changed; int live; } RtssTracker;
// Read the RTSS v2 frame sample for one PID, rejecting samples that stop updating.
int rtss_fps(RtssTracker *tracker,const volatile uint32_t *view,size_t size,uint32_t pid,uint64_t now);
#endif

#ifndef UMI_PERF_WIN_H
#define UMI_PERF_WIN_H
#include <windows.h>
#include "umi.h"

enum { PERFORMANCE_DONE=WM_APP+2 };
void performance_set(HWND win,int enabled);
int performance_read(WPARAM session,LPARAM packed,Performance *result);
#endif

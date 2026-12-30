#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <winhttp.h>
#include <stdio.h>
#include "perf_win.h"

static const WCHAR title[]=L"星海小站 · Umi Clock", cls[]=L"UmiClock_Window_v1";
static const WCHAR prefs[]=L"Software\\UmiClock";
static Scene scene;
static MONITORINFOEXW screens[32];
static int count,full,dragging;
static POINT origin;
static RECT start;
static ULONGLONG startTime;
static WCHAR selected[CCHDEVICENAME];
enum { FULL=1,FOCUS,SECONDS,ANIMATION,BRIGHT,DUSK,NIGHT,MINIMIZE,QUIT,
       CITY,REFRESH,OFF,EFFECTS,PERFORMANCE,THEMES=20,PREVIEWS=30,DISPLAY=100,
       WEATHER_DONE=WM_APP+1 };

static double seconds(void) { return (GetTickCount64()-startTime)/1000.; }
static void wide(const char *str,WCHAR *dest,int size) {
    if(!MultiByteToWideChar(CP_UTF8,0,str,-1,dest,size)) dest[0]=0;
}
static void change_city(const WCHAR *name) {
    char city[PLACE_SIZE]={0};
    if(!WideCharToMultiByte(CP_UTF8,0,name,-1,city,sizeof(city),NULL,NULL)) return;
    weather_set(&scene.weather,city);
    scene.previewUntil=0;
}
static int get_json(const char *host,const char *path,char *body) {
    WCHAR server[64],url[800];
    wide(host,server,64); wide(path,url,800);
    HINTERNET session=WinHttpOpen(L"UmiClock/1.1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                 WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    if(!session) return 0;
    WinHttpSetTimeouts(session,5000,6000,6000,10000);
    HINTERNET conn=WinHttpConnect(session,server,INTERNET_DEFAULT_HTTPS_PORT,0);
    HINTERNET req=conn?WinHttpOpenRequest(conn,L"GET",url,NULL,WINHTTP_NO_REFERER,
                                          WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):NULL;
    DWORD status=0,len=sizeof(status),total=0,n;
    int ok=0;
    if(req && WinHttpSendRequest(req,WINHTTP_NO_ADDITIONAL_HEADERS,0,NULL,0,0,0)
       && WinHttpReceiveResponse(req,NULL)
       && WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                              NULL,&status,&len,NULL) && status==200) {
        while(total<RESPONSE_SIZE-1 && WinHttpReadData(req,body+total,RESPONSE_SIZE-1-total,&n)) {
            if(!n) { body[total]=0; ok=1; break; }
            total+=n;
        }
    }
    if(req) WinHttpCloseHandle(req);
    if(conn) WinHttpCloseHandle(conn);
    WinHttpCloseHandle(session);
    return ok;
}
typedef struct { HWND win; Forecast job; } Request;
static DWORD WINAPI fetch_thread(void *data) {
    Request *request=data;
    weather_fetch(&request->job,get_json);
    if(!PostMessageW(request->win,WEATHER_DONE,0,(LPARAM)request)) free(request);
    return 0;
}
static void poll_weather(HWND win) {
    Forecast job;
    if(!weather_start(&scene.weather,seconds(),&job)) return;
    Request *request=malloc(sizeof(*request));
    if(request) {
        *request=(Request){win,job};
        HANDLE thread=CreateThread(NULL,0,fetch_thread,request,0,NULL);
        if(thread) { CloseHandle(thread); return; }
        free(request);
    }
    weather_accept(&scene.weather,seconds(),&job);
}
static INT_PTR CALLBACK city_dialog(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
    (void)lp;
    WCHAR text[PLACE_SIZE];
    if(msg==WM_INITDIALOG) {
        wide(scene.weather.location.place,text,PLACE_SIZE);
        SendDlgItemMessageW(dlg,202,EM_SETLIMITTEXT,60,0);
        SetDlgItemTextW(dlg,202,text);
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(wp)==IDOK) {
        GetDlgItemTextW(dlg,202,text,PLACE_SIZE);
        change_city(text);
        EndDialog(dlg,IDOK);
        return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
        EndDialog(dlg,IDCANCEL);
        return TRUE;
    }
    return FALSE;
}
static void load(void) {
    DWORD options=1, len=sizeof(options);
    RegGetValueW(HKEY_CURRENT_USER,prefs,L"Display",RRF_RT_REG_SZ,NULL,selected,
                 &(DWORD){sizeof(selected)});
    RegGetValueW(HKEY_CURRENT_USER,prefs,L"Options",RRF_RT_REG_DWORD,NULL,&options,&len);
    scene.seconds=options&1; scene.still=!!(options&2);
    scene.dim=(options&8)?155:(options&4)?76:0;
    scene.theme=((options>>4)&7)%THEME_COUNT;
    scene.effectsOff=!!(options&128);
    scene.showPerformance=!!(options&256);
    scene.performance=(Performance){-1,-1,-1};
    WCHAR city[PLACE_SIZE]={0};
    if(RegGetValueW(HKEY_CURRENT_USER,prefs,L"WeatherCity",RRF_RT_REG_SZ,NULL,city,
                    &(DWORD){sizeof(city)})==ERROR_SUCCESS) change_city(city);
}
static void save(void) {
    DWORD options=scene.seconds|scene.still*2|(scene.dim==155?8:scene.dim?4:0);
    options|=(scene.theme<<4)|(scene.effectsOff<<7)|(scene.showPerformance<<8);
    WCHAR city[PLACE_SIZE];
    wide(scene.weather.location.place,city,PLACE_SIZE);
    RegSetKeyValueW(HKEY_CURRENT_USER,prefs,L"WeatherCity",REG_SZ,city,(lstrlenW(city)+1)*sizeof(WCHAR));
    RegSetKeyValueW(HKEY_CURRENT_USER,prefs,L"Options",REG_DWORD,&options,sizeof(options));
    RegSetKeyValueW(HKEY_CURRENT_USER,prefs,L"Display",REG_SZ,selected,
                    (lstrlenW(selected)+1)*sizeof(WCHAR));
}
static BOOL CALLBACK collect(HMONITOR mon,HDC dc,LPRECT bounds,LPARAM data) {
    (void)dc; (void)bounds; (void)data;
    if(count>=32) return FALSE;
    MONITORINFOEXW *m=&screens[count];
    m->cbSize=sizeof(*m);
    if(GetMonitorInfoW(mon,(MONITORINFO*)m)) count++;
    return TRUE;
}
static int scan(void) {
    count=0;
    EnumDisplayMonitors(NULL,NULL,collect,0);
    int match=-1,best=-1,score=0;
    for(int i=0;i<count;i++) {
        RECT r=screens[i].rcMonitor;
        int w=r.right-r.left,h=r.bottom-r.top;
        if(!lstrcmpW(screens[i].szDevice,selected)) match=i;
        if(screens[i].dwFlags&MONITORINFOF_PRIMARY || !w || !h) continue;
        int ratio=100*max(w,h)/min(w,h);
        if(ratio>=225 && ratio>score && min(w,h)<=800) { best=i; score=ratio; }
    }
    return match>=0?match:best;
}
static void place(HWND win,int fullscreen,int display) {
    MONITORINFO info={.cbSize=sizeof(info)};
    if(display>=0 && display<count) {
        info.rcMonitor=screens[display].rcMonitor;
        info.rcWork=screens[display].rcWork;
    } else if(!GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&info)) return;
    RECT r=fullscreen?info.rcMonitor:info.rcWork;
    int w=r.right-r.left, h=r.bottom-r.top;
    full=fullscreen;
    if(!full) {
        int a=min(1080,w*4/5),b=min(h*4/5,a/4);
        if(w<h) { b=min(960,h*4/5); a=min(w*4/5,b/4); }
        r.left+=(w-a)/2; r.top+=(h-b)/2; w=a; h=b;
    }
    SetWindowPos(win,full?HWND_TOPMOST:HWND_NOTOPMOST,r.left,r.top,w,h,
                 SWP_SHOWWINDOW|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    InvalidateRect(win,NULL,FALSE);
}
static void command(HWND win,int id) {
    switch(id) {
        case FULL: place(win,!full,-1); break;
        case FOCUS: focus(&scene,seconds()); break;
        case SECONDS: scene.seconds^=1; break;
        case ANIMATION: scene.still^=1; break;
        case PERFORMANCE:
            scene.showPerformance^=1;
            scene.performance=(Performance){-1,-1,-1};
            performance_set(win,scene.showPerformance);
            break;
        case CITY:
            DialogBoxParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(201),win,city_dialog,0);
            break;
        case REFRESH: scene.weather.next=0; scene.previewUntil=0; break;
        case OFF: change_city(L""); break;
        case EFFECTS: scene.effectsOff^=1; scene.previewUntil=0; break;
        case BRIGHT: case DUSK: case NIGHT:
            scene.dim=id==NIGHT?155:id==DUSK?76:0; break;
        case MINIMIZE: ShowWindow(win,SW_MINIMIZE); return;
        case QUIT: DestroyWindow(win); return;
        default:
            if(id>=THEMES && id<THEMES+THEME_COUNT) { scene.theme=id-THEMES; break; }
            if(id>=PREVIEWS && id<PREVIEWS+SKY_COUNT) {
                scene.preview=id-PREVIEWS;
                scene.previewUntil=scene.preview?seconds()+30:0;
                break;
            }
            if(id<DISPLAY || id>=DISPLAY+count) return;
            lstrcpynW(selected,screens[id-DISPLAY].szDevice,CCHDEVICENAME);
            place(win,1,id-DISPLAY);
    }
    save();
    poll_weather(win);
    InvalidateRect(win,NULL,FALSE);
}
static void scene_menus(HMENU menu) {
    HMENU themes=CreatePopupMenu(),weather=CreatePopupMenu(),preview=CreatePopupMenu();
    WCHAR label[STATUS_SIZE];
    for(int i=0;i<THEME_COUNT;i++) {
        wide(theme_names[i],label,STATUS_SIZE);
        AppendMenuW(themes,scene.theme==(enum Theme)i?MF_CHECKED:0,THEMES+i,label);
    }
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)themes,L"画面主题");
    char status[STATUS_SIZE];
    weather_status(&scene.weather,status);
    wide(status,label,STATUS_SIZE);
    AppendMenuW(weather,MF_GRAYED,0,label);
    AppendMenuW(weather,0,CITY,L"设置城市…");
    if(scene.weather.location.place[0]) {
        AppendMenuW(weather,scene.weather.busy?MF_GRAYED:0,REFRESH,L"立即刷新");
        AppendMenuW(weather,0,OFF,L"关闭天气并清除城市");
    }
    AppendMenuW(weather,MF_SEPARATOR,0,NULL);
    AppendMenuW(weather,scene.effectsOff?0:MF_CHECKED,EFFECTS,L"天气联动画面");
    AppendMenuW(preview,0,PREVIEWS,L"结束预览");
    for(int i=CLEAR;i<SKY_COUNT;i++) {
        wide(sky_names[i],label,STATUS_SIZE);
        AppendMenuW(preview,0,PREVIEWS+i,label);
    }
    AppendMenuW(weather,MF_POPUP,(UINT_PTR)preview,L"天气预览（30 秒）");
    AppendMenuW(weather,MF_GRAYED,0,L"天气数据：Open-Meteo");
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)weather,L"当地天气");
}
static void menu(HWND win,POINT p) {
    scan();
    HMENU m=CreatePopupMenu(),displays=CreatePopupMenu(),light=CreatePopupMenu();
    MONITORINFOEXW current={.cbSize=sizeof(current)};
    GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),(MONITORINFO*)&current);
    for(int i=0;i<count;i++) {
        WCHAR label[96];
        RECT r=screens[i].rcMonitor;
        swprintf(label,96,L"显示器 %d   ·   %ld × %ld%s",i+1,r.right-r.left,r.bottom-r.top,
                 screens[i].dwFlags&MONITORINFOF_PRIMARY?L"   主屏":L"");
        AppendMenuW(displays,!lstrcmpW(screens[i].szDevice,current.szDevice)?MF_CHECKED:0,
                    DISPLAY+i,label);
    }
    AppendMenuW(light,!scene.dim?MF_CHECKED:0,BRIGHT,L"明亮");
    AppendMenuW(light,scene.dim==76?MF_CHECKED:0,DUSK,L"柔和");
    AppendMenuW(light,scene.dim==155?MF_CHECKED:0,NIGHT,L"夜灯");
    AppendMenuW(m,0,FULL,full?L"返回小窗\t双击 / F11":L"铺满当前屏幕\t双击 / F11");
    AppendMenuW(m,MF_POPUP,(UINT_PTR)displays,L"全屏显示到");
    AppendMenuW(m,MF_SEPARATOR,0,NULL);
    scene_menus(m);
    AppendMenuW(m,0,FOCUS,scene.finish>seconds()?L"取消专注\t空格":L"专注 25 分钟\t空格");
    AppendMenuW(m,scene.seconds?MF_CHECKED:0,SECONDS,L"显示秒数");
    AppendMenuW(m,scene.showPerformance?MF_CHECKED:0,PERFORMANCE,L"性能监控（FPS / CPU / GPU）");
    AppendMenuW(m,!scene.still?MF_CHECKED:0,ANIMATION,L"场景动画");
    AppendMenuW(m,MF_POPUP,(UINT_PTR)light,L"画面亮度");
    AppendMenuW(m,MF_SEPARATOR,0,NULL);
    AppendMenuW(m,0,MINIMIZE,L"最小化");
    AppendMenuW(m,0,QUIT,L"退出星海小站\tAlt+F4");
    int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,NULL);
    DestroyMenu(m);
    if(id) command(win,id);
}
static void paint(HWND win) {
    PAINTSTRUCT ps;
    HDC dc=BeginPaint(win,&ps);
    RECT r;
    GetClientRect(win,&r);
    if(r.right && r.bottom) {
        viewport(&scene,r.right,r.bottom);
        SYSTEMTIME st;
        GetLocalTime(&st);
        struct tm local={.tm_hour=st.wHour,.tm_min=st.wMinute,.tm_sec=st.wSecond,
            .tm_mday=st.wDay,.tm_mon=st.wMonth-1,.tm_year=st.wYear-1900,.tm_wday=st.wDayOfWeek};
        render(&scene,&local,seconds());
        BITMAPINFO bmp={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),
            .biWidth=scene.w,.biHeight=-scene.h,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
        SetStretchBltMode(dc,COLORONCOLOR);
        StretchDIBits(dc,0,0,r.right,r.bottom,0,0,scene.w,scene.h,scene.pixels,
                      &bmp,DIB_RGB_COLORS,SRCCOPY);
    }
    EndPaint(win,&ps);
}
static LRESULT CALLBACK events(HWND win,UINT msg,WPARAM key,LPARAM pos) {
    switch(msg) {
        case WM_PAINT: paint(win); return 0;
        case WM_ERASEBKGND: return 1;
        case PERFORMANCE_DONE:
            if(scene.showPerformance && performance_read(key,pos,&scene.performance) && !IsIconic(win))
                InvalidateRect(win,NULL,FALSE);
            return 0;
        case WEATHER_DONE: {
            Request *request=(Request *)pos;
            weather_accept(&scene.weather,seconds(),&request->job);
            free(request);
            InvalidateRect(win,NULL,FALSE);
            return 0;
        }
        case WM_TIMER:
            poll_weather(win);
            if(!IsIconic(win)) InvalidateRect(win,NULL,FALSE);
            SetTimer(win,1,IsIconic(win)?500:cadence(&scene,seconds()),NULL);
            return 0;
        case WM_SIZE: InvalidateRect(win,NULL,FALSE); return 0;
        case WM_DISPLAYCHANGE: {
            int next=scan();
            if(full || !MonitorFromWindow(win,MONITOR_DEFAULTTONULL)) place(win,next>=0,next);
            return 0;
        }
        case WM_CONTEXTMENU: {
            POINT p={GET_X_LPARAM(pos),GET_Y_LPARAM(pos)};
            if(pos==-1) GetCursorPos(&p);
            menu(win,p); return 0;
        }
        case WM_LBUTTONDBLCLK: command(win,FULL); return 0;
        case WM_LBUTTONDOWN:
            GetCursorPos(&origin); GetWindowRect(win,&start);
            SetCapture(win); dragging=0; return 0;
        case WM_MOUSEMOVE:
            if(!full && GetCapture()==win && (key&MK_LBUTTON)) {
                POINT p; GetCursorPos(&p);
                int dx=p.x-origin.x,dy=p.y-origin.y;
                if(abs(dx)+abs(dy)>4) dragging=1;
                if(dragging) SetWindowPos(win,NULL,start.left+dx,start.top+dy,0,0,
                                         SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
            }
            return 0;
        case WM_LBUTTONUP:
            if(GetCapture()==win) {
                ReleaseCapture();
                RECT r; GetClientRect(win,&r);
                if(!dragging && r.right && r.bottom)
                    interact(&scene,seconds(),GET_X_LPARAM(pos)*scene.w/r.right,
                             GET_Y_LPARAM(pos)*scene.h/r.bottom);
            }
            return 0;
        case WM_KEYDOWN:
            if(pos&(1L<<30)) return 0;
            if(key==VK_ESCAPE) command(win,full?FULL:QUIT);
            if(key==VK_F11 || key==VK_RETURN) command(win,FULL);
            if(key==VK_SPACE) command(win,FOCUS);
            return 0;
        case WM_DESTROY: performance_set(win,0); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(win,msg,key,pos);
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE prev,LPSTR cmd,int show) {
    (void)prev; (void)cmd; (void)show;
    HWND existing=FindWindowW(cls,NULL);
    if(existing) {
        if(IsIconic(existing)) ShowWindow(existing,SW_RESTORE);
        SetForegroundWindow(existing); return 0;
    }
    startTime=GetTickCount64();
    load();
    WNDCLASSW wc={.style=CS_DBLCLKS,.lpfnWndProc=events,.hInstance=instance,
        .hCursor=LoadCursorW(NULL,IDC_ARROW),.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101)),
        .lpszClassName=cls};
    if(!RegisterClassW(&wc)) return 1;
    HWND win=CreateWindowExW(WS_EX_APPWINDOW,cls,title,WS_POPUP|WS_MINIMIZEBOX|WS_SYSMENU,
                             0,0,1,1,NULL,NULL,instance,NULL);
    if(!win) return 1;
    int next=scan();
    place(win,next>=0,next);
    ShowWindow(win,SW_SHOW);
    UpdateWindow(win);
    performance_set(win,scene.showPerformance);
    SetTimer(win,1,66,NULL);
    MSG msg;
    while(GetMessageW(&msg,NULL,0,0)>0) {
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    return 0;
}

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <stdio.h>
#include "umi.h"

static const WCHAR title[]=L"星海小站 · Umi Clock", cls[]=L"UmiClock_Window_v1";
static const WCHAR prefs[]=L"Software\\UmiClock";
static Scene scene;
static MONITORINFOEXW screens[32];
static int count,full,dragging;
static POINT origin;
static RECT start;
static ULONGLONG startTime;
static WCHAR selected[CCHDEVICENAME];
enum { FULL=1,FOCUS,SECONDS,ANIMATION,BRIGHT,DUSK,NIGHT,MINIMIZE,QUIT,DISPLAY=100 };

static double seconds(void) { return (GetTickCount64()-startTime)/1000.; }
static void load(void) {
    DWORD options=1, len=sizeof(options);
    RegGetValueW(HKEY_CURRENT_USER,prefs,L"Display",RRF_RT_REG_SZ,NULL,selected,
                 &(DWORD){sizeof(selected)});
    RegGetValueW(HKEY_CURRENT_USER,prefs,L"Options",RRF_RT_REG_DWORD,NULL,&options,&len);
    scene.seconds=options&1; scene.still=!!(options&2);
    scene.dim=(options&8)?155:(options&4)?76:0;
}
static void save(void) {
    DWORD options=scene.seconds|scene.still*2|(scene.dim==155?8:scene.dim?4:0);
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
        case BRIGHT: case DUSK: case NIGHT:
            scene.dim=id==NIGHT?155:id==DUSK?76:0; break;
        case MINIMIZE: ShowWindow(win,SW_MINIMIZE); return;
        case QUIT: DestroyWindow(win); return;
        default:
            if(id<DISPLAY || id>=DISPLAY+count) return;
            lstrcpynW(selected,screens[id-DISPLAY].szDevice,CCHDEVICENAME);
            place(win,1,id-DISPLAY);
    }
    save();
    InvalidateRect(win,NULL,FALSE);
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
    AppendMenuW(m,0,FOCUS,scene.finish>seconds()?L"取消专注\t空格":L"专注 25 分钟\t空格");
    AppendMenuW(m,scene.seconds?MF_CHECKED:0,SECONDS,L"显示秒数");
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
        case WM_TIMER:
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
        case WM_DESTROY: PostQuitMessage(0); return 0;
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
    SetTimer(win,1,66,NULL);
    MSG msg;
    while(GetMessageW(&msg,NULL,0,0)>0) {
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    return 0;
}

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <stdint.h>
#include <stdio.h>

#pragma comment(lib, "psapi.lib")
#define ID_REFRESH 101
#define ID_CLEAN 102
#define ID_OPT 103
#define ID_STATUS 104
#define ID_RAM 105
#define ID_CPU 106

static HWND hStatus, hRam, hCpu, hWnd;
static ULONGLONG lastIdle=0,lastKernel=0,lastUser=0;
static double cpuPct=0;

static void SetFont(HWND h, int size, int weight) {
    HFONT f=CreateFontW(size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
      OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
    SendMessageW(h,WM_SETFONT,(WPARAM)f,TRUE);
}
static void UpdateStats(void) {
    MEMORYSTATUSEX m={0}; m.dwLength=sizeof(m);
    if(GlobalMemoryStatusEx(&m)) {
        wchar_t b[128]; swprintf(b,128,L"RAM: %llu%% used  |  %llu / %llu GB",
          (unsigned long long)m.dwMemoryLoad,
          (unsigned long long)(m.ullTotalPhys-m.ullAvailPhys)/(1024ull*1024ull*1024ull),
          (unsigned long long)m.ullTotalPhys/(1024ull*1024ull*1024ull));
        SetWindowTextW(hRam,b);
    }
    FILETIME idle,kernel,user;
    if(GetSystemTimes(&idle,&kernel,&user)) {
        ULARGE_INTEGER i,k,u; i.LowPart=idle.dwLowDateTime;i.HighPart=idle.dwHighDateTime;
        k.LowPart=kernel.dwLowDateTime;k.HighPart=kernel.dwHighDateTime;
        u.LowPart=user.dwLowDateTime;u.HighPart=user.dwHighDateTime;
        if(lastKernel) {
            ULONGLONG dt=(k.QuadPart-lastKernel)+(u.QuadPart-lastUser);
            ULONGLONG di=i.QuadPart-lastIdle;
            if(dt) cpuPct=(double)(dt-di)*100.0/(double)dt;
        }
        lastIdle=i.QuadPart;lastKernel=k.QuadPart;lastUser=u.QuadPart;
        wchar_t b[80]; swprintf(b,80,L"CPU: %.1f%%",cpuPct); SetWindowTextW(hCpu,b);
    }
}
static void CleanMemory(void) {
    DWORD self=GetCurrentProcessId(), cleaned=0;
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(snap!=INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe={0}; pe.dwSize=sizeof(pe);
        if(Process32FirstW(snap,&pe)) do {
            if(pe.th32ProcessID==self || pe.th32ProcessID==0) continue;
            HANDLE p=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_SET_QUOTA,FALSE,pe.th32ProcessID);
            if(p) { if(EmptyWorkingSet(p)) cleaned++; CloseHandle(p); }
        } while(Process32NextW(snap,&pe));
        CloseHandle(snap);
    }
    wchar_t b[160]; swprintf(b,160,L"Memory cleanup complete. Processed %lu processes. Windows may refill RAM as needed.",cleaned);
    SetWindowTextW(hStatus,b);
    UpdateStats();
}
static void Optimize(void) {
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
    SetWindowTextW(hStatus,L"Safe optimization: refreshed system stats. No system services or startup items were disabled.");
    UpdateStats();
}
static LRESULT CALLBACK WndProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
    case WM_CREATE: {
        hWnd=w;
        HWND title=CreateWindowW(L"STATIC",L"takboost9",WS_CHILD|WS_VISIBLE,28,20,390,48,w,0,0,0);
        SetFont(title,34,FW_BOLD);
        hRam=CreateWindowW(L"STATIC",L"RAM: loading...",WS_CHILD|WS_VISIBLE,30,95,420,32,w,(HMENU)ID_RAM,0,0); SetFont(hRam,20,FW_SEMIBOLD);
        hCpu=CreateWindowW(L"STATIC",L"CPU: loading...",WS_CHILD|WS_VISIBLE,30,140,420,32,w,(HMENU)ID_CPU,0,0); SetFont(hCpu,20,FW_SEMIBOLD);
        HWND clean=CreateWindowW(L"BUTTON",L"MEMORY CLEANUP",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,30,205,190,48,w,(HMENU)ID_CLEAN,0,0); SetFont(clean,12,FW_BOLD);
        HWND opt=CreateWindowW(L"BUTTON",L"OPTIMIZE",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,235,205,150,48,w,(HMENU)ID_OPT,0,0); SetFont(opt,12,FW_BOLD);
        hStatus=CreateWindowW(L"STATIC",L"Ready. Safe Windows memory cleanup.",WS_CHILD|WS_VISIBLE,30,275,440,48,w,(HMENU)ID_STATUS,0,0); SetFont(hStatus,12,FW_NORMAL);
        SetTimer(w,1,1000,NULL); UpdateStats(); return 0;
    }
    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT d=(LPDRAWITEMSTRUCT)lp; HBRUSH br=CreateSolidBrush(d->CtlID==ID_CLEAN?RGB(91,70,220):RGB(36,150,190));
        FillRect(d->hDC,&d->rcItem,br); DeleteObject(br); SetBkMode(d->hDC,TRANSPARENT);
        SetTextColor(d->hDC,RGB(255,255,255)); DrawTextW(d->hDC,d->CtlID==ID_CLEAN?L"MEMORY CLEANUP":L"OPTIMIZE",-1,&d->rcItem,DT_CENTER|DT_VCENTER|DT_SINGLELINE); return TRUE;
    }
    case WM_COMMAND:
        if(LOWORD(wp)==ID_CLEAN) CleanMemory();
        if(LOWORD(wp)==ID_OPT) Optimize();
        return 0;
    case WM_TIMER: UpdateStats(); return 0;
    case WM_DESTROY: KillTimer(w,1); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE prev,PWSTR cmd,int show) {
    WNDCLASSW wc={0}; wc.lpfnWndProc=WndProc; wc.hInstance=inst; wc.lpszClassName=L"TakBoost9Window";
    wc.hCursor=LoadCursor(NULL,IDC_ARROW); wc.hbrBackground=CreateSolidBrush(RGB(14,17,38));
    wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1)); RegisterClassW(&wc);
    HWND w=CreateWindowW(wc.lpszClassName,L"takboost9",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,
      CW_USEDEFAULT,CW_USEDEFAULT,510,390,NULL,NULL,inst,NULL);
    if(!w) return 1; ShowWindow(w,show); UpdateWindow(w);
    MSG m; while(GetMessageW(&m,NULL,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);} return (int)m.wParam;
}

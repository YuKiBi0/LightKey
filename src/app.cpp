#include "ui.h"
#include "clipboard.h"
#include <windowsx.h>

namespace {
using namespace ui;
constexpr wchar_t className[] = L"LightKey.Window.1";
constexpr UINT trayMsg = WM_APP + 1, openMsg = WM_APP + 2;
View v;

HWND win, part[Count];
HFONT inputFont;
int inputDpi, originalLength;
bool syncingLength;
UINT restartMsg;
NOTIFYICONDATAW tray{};
int hover = -1;
bool keyboard = false, hasTray = false;

void installTray() {
    tray.cbSize = sizeof tray;
    tray.hWnd = win;
    tray.uID = 1;
    tray.uFlags = NIF_MESSAGE|NIF_ICON|NIF_TIP;
    tray.uCallbackMessage = trayMsg;
    tray.hIcon = v.icon;
    lstrcpyW(tray.szTip,v.hotkey ? L"密码生成器  ·  Ctrl + Alt + P" : L"密码生成器");
    hasTray = Shell_NotifyIconW(NIM_ADD,&tray);
}

void regenerate() {
    generate(v.options,v.secret);
    InvalidateRect(part[Preview],nullptr,FALSE);
    EnableWindow(part[Copy],*v.secret.text != 0);
}

void displayLength() {
    syncingLength = true;
    SetDlgItemInt(win,Length,v.options.length[v.options.mode],FALSE);
    syncingLength = false;
}

void slide(int pos, bool fromEdit=false) {
    auto& o = v.options;
    auto r = ranges[o.mode];
    pos = std::clamp(pos,r.min,r.max);
    if (pos == o.length[o.mode]) return;
    o.length[o.mode] = pos;
    SendMessageW(part[Slider],TBM_SETPOS,TRUE,pos);
    InvalidateRect(part[Slider],nullptr,FALSE);
    if (!fromEdit) displayLength();
    regenerate();
}

void readLength(bool commit) {
    wchar_t text[5]{};
    int n = GetWindowTextW(part[Length],text,5);
    bool valid = n >= 1 && n <= 3;
    int value = 0;
    for (int i=0;valid && i<n;++i) {
        valid = text[i] >= '0' && text[i] <= '9';
        value = value*10 + text[i]-'0';
    }
    const auto r = ranges[v.options.mode];
    // A leading "1" must stay editable while the user is typing "128".
    if (valid && (commit || (value>=r.min && value<=r.max))) slide(value,true);
    if (commit) displayLength();
}

void layout(bool center=false) {
    auto& o = v.options;
    Box b = v.box(Panel);
    int w = v.px(b.w), h = v.px(b.h);
    RECT rect;
    GetWindowRect(win,&rect);
    POINT pt;
    GetCursorPos(&pt);
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(center ? MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST) :
        MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi);
    RECT work = mi.rcWork;
    int x = center ? (work.left+work.right-w)/2 : rect.left;
    int y = center ? (work.top+work.bottom-h)/2 : rect.top;
    x = std::max<int>(work.left,std::min<int>(x,work.right-w));
    y = std::max<int>(work.top,std::min<int>(y,work.bottom-h));
    SetWindowPos(win,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
    if (inputDpi!=v.dpi) {
        HFONT font = CreateFontW(-v.px(14),0,0,0,600,0,0,0,DEFAULT_CHARSET,0,0,
            CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
        SendMessageW(part[Length],WM_SETFONT,WPARAM(font),FALSE);
        if (inputFont) DeleteObject(inputFont);
        inputFont = font;
        inputDpi = v.dpi;
    }
    for (int id=1;id<Count;++id) {
        Box p = v.box(id);
        bool hide = o.mode==Pin && (id==First || id==Second);
        SetWindowPos(part[id],nullptr,v.px(p.x),v.px(p.y),v.px(p.w),v.px(p.h),
            SWP_NOZORDER|SWP_NOACTIVATE|(hide?SWP_HIDEWINDOW:SWP_SHOWWINDOW));
        if (id!=Length) SetWindowTextW(part[id],v.label(id));
        if (id>=RandomTab && id<=PinTab)
            Button_SetCheck(part[id],id == RandomTab+o.mode);
        if (id==First || id==Second) Button_SetCheck(part[id],v.toggle(id));
    }
    auto range = ranges[o.mode];
    SendMessageW(part[Slider],TBM_SETRANGE,FALSE,MAKELPARAM(range.min,range.max));
    SendMessageW(part[Slider],TBM_SETPOS,TRUE,o.length[o.mode]);
    displayLength();
    RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
}

void showWindow() {
    keyboard = false;
    regenerate();
    layout(true);
    ShowWindow(win,SW_SHOWNORMAL);
    SetForegroundWindow(win);
    SetFocus(part[Copy]);
}
void hideWindow() {
    if (GetFocus()==part[Length]) SetFocus(part[Slider]);
    v.secret.clear();
    ShowWindow(win,SW_HIDE);
    hover = -1;
    if (!hasTray && !v.hotkey) {
        installTray();
        if (!hasTray) ShowWindow(win,SW_MINIMIZE);
    }
}
void command(int id) {
    if (id==Close) { hideWindow(); return; }
    if (id==Copy) {
        if (copyPassword(win,v.secret.text)) hideWindow();
        else MessageBoxW(win,L"无法写入剪贴板，请稍后重试。",L"密码生成器",MB_ICONWARNING);
        return;
    }
    if (id>=RandomTab && id<=PinTab) {
        v.options.mode = static_cast<Mode>(id-RandomTab);
        layout();
    } else if (id==First || id==Second) {
        bool& enabled = v.toggle(id);
        enabled = !enabled;
        Button_SetCheck(part[id],enabled);
        InvalidateRect(part[id],nullptr,FALSE);
    } else if (id!=Refresh) return;
    regenerate();
}

// Keep native text selection, paste, caret and accessibility behavior.
LRESULT CALLBACK lengthProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR) {
    if (msg==WM_LBUTTONDOWN && GetFocus()!=hwnd) {
        SetFocus(hwnd);
        return 0;
    }
    if (msg==WM_KEYDOWN) {
        if (wp==VK_RETURN || wp==VK_ESCAPE) {
            if (wp==VK_ESCAPE) {
                slide(originalLength);
                displayLength();
            }
            SetFocus(part[Slider]);
            return 0;
        }
        if (wp=='A' && GetKeyState(VK_CONTROL)<0) {
            Edit_SetSel(hwnd,0,-1);
            return 0;
        }
        if (wp==VK_UP || wp==VK_DOWN) {
            slide(v.options.length[v.options.mode]+(wp==VK_UP?1:-1));
            Edit_SetSel(hwnd,0,-1);
            return 0;
        }
    }
    return DefSubclassProc(hwnd,msg,wp,lp);
}

LRESULT CALLBACK control(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR key,DWORD_PTR) {
    int id = int(key);
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PRINTCLIENT: paint(reinterpret_cast<HDC>(wp),v,id); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd,&ps);
        paint(dc,v,id,id==hover,GetCapture()==hwnd,keyboard && GetFocus()==hwnd);
        EndPaint(hwnd,&ps);
        return 0;
    }
    case WM_SETFOCUS: case WM_KILLFOCUS: case WM_CAPTURECHANGED:
        InvalidateRect(hwnd,nullptr,FALSE); break;
    case WM_LBUTTONDOWN:
        keyboard = false;
        if (id==Slider) {
            SetFocus(hwnd);
            SetCapture(hwnd);
        }
        InvalidateRect(hwnd,nullptr,FALSE);
        if (id!=Slider) break;
        [[fallthrough]];
    case WM_MOUSEMOVE:
        if (id != hover) {
            hover = id;
            TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,hwnd,0};
            TrackMouseEvent(&t);
            InvalidateRect(hwnd,nullptr,FALSE);
        }
        if (id==Slider && GetCapture()==hwnd) {
            auto r = ranges[v.options.mode];
            int x = std::clamp<int>(GET_X_LPARAM(lp)-v.px(91),0,v.px(243));
            slide(r.min+MulDiv(x,r.max-r.min,v.px(243)));
            return 0;
        }
        break;
    case WM_LBUTTONUP:
        if (id==Slider) {ReleaseCapture(); return 0;}
        break;
    case WM_MOUSELEAVE:
        if (hover==id) hover=-1;
        InvalidateRect(hwnd,nullptr,FALSE); break;
    case WM_SETCURSOR:
        if (id!=Preview) { SetCursor(LoadCursorW(nullptr,IDC_HAND)); return TRUE; }
        break;
    }
    return DefSubclassProc(hwnd,msg,wp,lp);
}

void menu() {
    POINT pt;
    GetCursorPos(&pt);
    HMENU popup = CreatePopupMenu();
    AppendMenuW(popup,MF_STRING,1,L"打开密码生成器");
    AppendMenuW(popup,MF_STRING,2,L"关于密码生成器");
    AppendMenuW(popup,MF_SEPARATOR,0,nullptr);
    AppendMenuW(popup,MF_STRING,3,L"退出");
    SetForegroundWindow(win);
    int choice = TrackPopupMenu(popup,TPM_RIGHTBUTTON|TPM_RETURNCMD,pt.x,pt.y,0,win,nullptr);
    DestroyMenu(popup);
    PostMessageW(win,WM_NULL,0,0);
    if (choice==1) showWindow();
    if (choice==2) MessageBoxW(win,L"密码生成器  1.0.2\n\n"
        L"本机生成，不保存密码历史。\n\n"
        L"EFF Long Wordlist · Joseph Bonneau, EFF\n"
        L"https://www.eff.org/dice\nCC BY 4.0 · https://creativecommons.org/licenses/by/4.0/",
        L"关于密码生成器",MB_OK);
    if (choice==3) DestroyWindow(win);
}

LRESULT CALLBACK windowProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg && msg==restartMsg) { installTray(); return 0; }
    switch(msg) {
    case WM_NCCALCSIZE: return 0;
    case WM_NCHITTEST: {
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        ScreenToClient(hwnd,&p);
        return p.y<v.px(23) || p.x<v.px(23) || p.x>v.px(width-23) ? HTCAPTION : HTCLIENT;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PRINTCLIENT: paint(reinterpret_cast<HDC>(wp),v,Panel); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(hwnd,&ps);
        paint(dc,v,Panel);
        EndPaint(hwnd,&ps);
        return 0;
    }
    case WM_DPICHANGED: {
        v.dpi = HIWORD(wp);
        auto r = reinterpret_cast<RECT*>(lp);
        SetWindowPos(hwnd,nullptr,r->left,r->top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        if (part[Close]) layout();
        return 0;
    }
    case WM_CTLCOLOREDIT: {
        HDC dc = HDC(wp);
        SetTextColor(dc,RGB(ink>>16,ink>>8,ink));
        auto bg = RGB(overlay>>16,overlay>>8,overlay);
        SetBkColor(dc,bg);
        SetDCBrushColor(dc,bg);
        return LRESULT(GetStockObject(DC_BRUSH));
    }
    case WM_LBUTTONDOWN:
        if (GET_X_LPARAM(lp)>=v.px(378) && GET_X_LPARAM(lp)<=v.px(431) &&
            GET_Y_LPARAM(lp)>=v.px(188) && GET_Y_LPARAM(lp)<=v.px(221)) {
            SetFocus(part[Length]);
            Edit_SetSel(part[Length],0,-1);
        } else if (GetFocus()==part[Length]) SetFocus(part[Slider]);
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp)==Length) {
            if (syncingLength) return 0;
            switch (HIWORD(wp)) {
            case EN_CHANGE: readLength(false); break;
            case EN_SETFOCUS:
                originalLength=v.options.length[v.options.mode];
                v.editing=true;
                Edit_SetSel(part[Length],0,-1);
                InvalidateRect(hwnd,nullptr,FALSE);
                break;
            case EN_KILLFOCUS:
                v.editing=false;
                readLength(true);
                InvalidateRect(hwnd,nullptr,FALSE);
                break;
            }
            return 0;
        }
        if (HIWORD(wp)==BN_CLICKED) command(LOWORD(wp));
        return 0;
    case WM_HSCROLL:
        if (HWND(lp)==part[Slider]) slide(int(SendMessageW(part[Slider],TBM_GETPOS,0,0)));
        return 0;
    case WM_HOTKEY: case openMsg: showWindow(); return 0;
    case trayMsg:
        if (lp==WM_LBUTTONUP) {
            if (IsWindowVisible(win) && !IsIconic(win)) hideWindow(); else showWindow();
        }
        if (lp==WM_RBUTTONUP) menu();
        return 0;
    case WM_CLOSE: hideWindow(); return 0;
    case WM_DESTROY:
        Shell_NotifyIconW(NIM_DELETE,&tray);
        UnregisterHotKey(hwnd,1);
        if (inputFont) DeleteObject(inputFont);
        PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}

bool create(HINSTANCE instance) {
    INITCOMMONCONTROLSEX controls{sizeof controls,ICC_BAR_CLASSES|ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    v.icon = LoadIconW(instance,MAKEINTRESOURCEW(1));
    WNDCLASSW wc{};
    wc.lpfnWndProc=windowProc;
    wc.hInstance=instance;
    wc.hIcon=v.icon;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.lpszClassName=className;
    if (!RegisterClassW(&wc)) return false;
    win=CreateWindowExW(WS_EX_TOOLWINDOW,className,L"密码生成器",
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,0,0,1,1,nullptr,nullptr,instance,nullptr);
    if (!win) return false;
    v.dpi = GetDpiForWindow(win);
    for (int id=1;id<Count;++id) {
        DWORD style = WS_CHILD | WS_TABSTOP;
        auto cls = L"BUTTON";
        if (id==Preview) {cls=L"STATIC"; style=WS_CHILD|SS_OWNERDRAW;}
        if (id==Slider) {cls=TRACKBAR_CLASSW; style |= TBS_NOTICKS;}
        if (id==Length) {cls=L"EDIT"; style |= ES_NUMBER|ES_CENTER|ES_AUTOHSCROLL;}
        if (id==First || id==Second || (id>=RandomTab && id<=PinTab)) style |= BS_CHECKBOX | BS_PUSHLIKE;
        part[id] = CreateWindowExW(0,cls,v.label(id),style,0,0,1,1,win,HMENU(INT_PTR(id)),instance,nullptr);
        if (!part[id] || !SetWindowSubclass(part[id],id==Length?lengthProc:control,id,0)) return false;
        if (id==Length) Edit_LimitText(part[id],3);
    }
    return true;
}

int run(HINSTANCE instance) {
    if (!create(instance)) return 1;
    restartMsg = RegisterWindowMessageW(L"TaskbarCreated");
    v.hotkey = RegisterHotKey(win,1,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'P');
    installTray();
    showWindow();
    if (!v.hotkey) MessageBoxW(win,L"Ctrl + Alt + P 已被占用，可点击托盘图标打开密码生成器。",L"密码生成器",MB_ICONINFORMATION);
    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        if (msg.message==WM_KEYDOWN) {
            bool editing = msg.hwnd==part[Length];
            if (editing && (msg.wParam==VK_RETURN || msg.wParam==VK_ESCAPE)) {
                DispatchMessageW(&msg);
                continue;
            }
            if (msg.wParam==VK_ESCAPE) {hideWindow(); continue;}
            if (msg.wParam==VK_RETURN || (!editing && msg.wParam=='C' && GetKeyState(VK_CONTROL)<0)) {
                if (*v.secret.text) command(Copy);
                continue;
            }
            if (msg.wParam==VK_F5) {command(Refresh); continue;}
            if (msg.wParam==VK_TAB) {
                keyboard=true;
                SetFocus(GetNextDlgTabItem(win,GetFocus(),GetKeyState(VK_SHIFT)<0));
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
}

#ifndef LIGHTKEY_TEST
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int) {
    HANDLE lock = CreateMutexW(nullptr,FALSE,L"Local\\LightKey.SingleInstance.1");
    if (GetLastError()==ERROR_ALREADY_EXISTS) {
        if (auto existing = FindWindowW(className,nullptr)) {
            DWORD pid;
            GetWindowThreadProcessId(existing,&pid);
            AllowSetForegroundWindow(pid);
            PostMessageW(existing,openMsg,0,0);
        }
        return 0;
    }
    Gdiplus::GdiplusStartupInput startup;
    ULONG_PTR token;
    if (GdiplusStartup(&token,&startup,nullptr)!=Gdiplus::Ok) return 1;
    int result = run(instance);
    Gdiplus::GdiplusShutdown(token);
    CloseHandle(lock);
    return result;
}
#endif

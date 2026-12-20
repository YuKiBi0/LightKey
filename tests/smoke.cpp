#define LIGHTKEY_TEST
#include "app.cpp"
#include <psapi.h>
#include <cstdio>
#include <cassert>

void memory(const char* state) {
    PROCESS_MEMORY_COUNTERS_EX counters{};
    assert(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),sizeof counters));
    printf("%s: working set %zu KiB, private commit %zu KiB\n",state,
        counters.WorkingSetSize/1024,counters.PrivateUsage/1024);
}

void render(const wchar_t* name) {
    // Deterministic public examples only. Never write a generated credential to disk.
    HDC dc=GetDC(win), out=CreateCompatibleDC(dc);
    auto panel=v.box(Panel);
    HBITMAP bmp=CreateCompatibleBitmap(dc,v.px(panel.w),v.px(panel.h));
    auto prior=SelectObject(out,bmp);
    for (int id=0;id<Count;++id) {
        if (v.options.mode==Pin && (id==First || id==Second)) continue;
        auto b=v.box(id);
        SetViewportOrgEx(out,v.px(b.x),v.px(b.y),nullptr);
        if (id==Length) {
            SendMessageW(part[id],WM_PRINTCLIENT,WPARAM(out),PRF_CLIENT|PRF_ERASEBKGND);
        } else paint(out,v,id);
    }
    SelectObject(out,prior);
    {
        Bitmap image(bmp,nullptr);
        const CLSID png = {0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        assert(image.Save(name,&png,nullptr)==Ok);
    }
    DeleteObject(bmp);
    DeleteDC(out);
    ReleaseDC(win,dc);
}

void click(int id) { SendMessageW(part[id],BM_CLICK,0,0); }

void enterLength(const wchar_t* value,int expected) {
    Edit_SetSel(part[Length],0,-1);
    for (const wchar_t* p=value;*p;++p) SendMessageW(part[Length],WM_CHAR,*p,0);
    readLength(true);
    assert(int(GetDlgItemInt(win,Length,nullptr,FALSE))==expected);
    assert(SendMessageW(part[Slider],TBM_GETPOS,0,0)==expected);
    assert(v.options.length[v.options.mode]==expected);
}

int main(int argc,char** argv) {
    (void)&run;
    GdiplusStartupInput startup;
    ULONG_PTR token;
    assert(GdiplusStartup(&token,&startup,nullptr)==Ok);
    assert(create(GetModuleHandleW(nullptr)));
    v.hotkey=true;
    layout(true);
    v.dpi = 96;
    layout();
    enterLength(L"1",8);
    enterLength(L"128",128);
    assert(wcslen(v.secret.text)==128);
    enterLength(L"999",128);
    enterLength(L"47",47);
    SetWindowTextW(part[Length],L"");
    readLength(true);
    assert(GetDlgItemInt(win,Length,nullptr,FALSE)==47);
    enterLength(L"32",32);
    wcscpy(v.secret.text,L"F7kMt9RxvZ2hQb6Wp4YjTn8Da3Ncq5Ls");
    render(L"build/previews/random.png");
    click(Second);
    assert(v.options.symbols && Button_GetCheck(part[Second])==BST_CHECKED);
    SendMessageW(part[Slider],WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(334,19));
    SendMessageW(part[Slider],WM_LBUTTONUP,0,0);
    assert(wcslen(v.secret.text)==128 && GetDlgItemInt(win,Length,nullptr,FALSE)==128);
    click(PhraseTab);
    assert(v.options.mode==Phrase && wcslen(v.secret.text)>=23);
    wcscpy(v.secret.text,L"coral-meadow-still-cabin-flute-paper");
    render(L"build/previews/phrase.png");
    enterLength(L"15",15);
    enterLength(L"99",15);
    click(Second);
    v.secret.clear();
    for(int i=0;i<15;++i) wcscat(v.secret.text,i?L"-abdominal":L"abdominal");
    wcscat(v.secret.text,L"2");
    render(L"build/previews/long-phrase.png");
    click(PinTab);
    assert(v.options.mode==Pin && wcslen(v.secret.text)==6);
    wcscpy(v.secret.text,L"013758");
    render(L"build/previews/pin.png");
    enterLength(L"12",12);
    assert(wcslen(v.secret.text)==12);
    enterLength(L"13",12);
    enterLength(L"3",4);
    click(PhraseTab);
    assert(GetDlgItemInt(win,Length,nullptr,FALSE)==15);
    click(RandomTab);
    assert(v.options.symbols && wcslen(v.secret.text)==128);
    v.dpi=144;
    layout();
    v.secret.clear();
    for(int i=0;i<4;++i) wcscat(v.secret.text,L"F7kMt9RxvZ2hQb6Wp4YjTn8Da3Ncq5Ls");
    render(L"build/previews/long.png");
    click(Close);
    assert(!v.secret.text[0]);
    if (argc==2 && !strcmp(argv[1],"--ci-clipboard")) {
        assert(GetEnvironmentVariableW(L"GITHUB_ACTIONS",nullptr,0));
        wchar_t expected[maxPhraseLength+1]{};
        for(int i=0;i<15;++i) wcscat(expected,i?L"-abdominal":L"abdominal");
        wcscat(expected,L"2");
        wcscpy(v.secret.text,expected);
        click(Copy);
        assert(!v.secret.text[0] && !IsWindowVisible(win));
        assert(IsClipboardFormatAvailable(RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing")));
        MSG msg;
        const auto start = GetTickCount64();
        while (GetTickCount64()-start < 31000) {
            while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) DispatchMessageW(&msg);
            Sleep(100);
        }
        assert(IsClipboardFormatAvailable(CF_UNICODETEXT));
        DestroyWindow(win);
        assert(OpenClipboard(nullptr));
        const auto data = GetClipboardData(CF_UNICODETEXT);
        assert(data);
        auto text = static_cast<const wchar_t*>(GlobalLock(data));
        assert(text && !wcscmp(text,expected));
        GlobalUnlock(data);
        CloseClipboard();
    }
    if (argc==2 && !strcmp(argv[1],"--window")) {
        v.dpi=GetDpiForWindow(win);
        v.options=Options{};
        showWindow();
        RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
        memory("visible");
        HWND field=part[Length];
        auto type = [&](const wchar_t* digits,WPARAM key) {
            SendMessageW(field,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(12,8));
            SendMessageW(field,WM_LBUTTONUP,0,MAKELPARAM(12,8));
            assert(GetFocus()==field && v.editing);
            for (auto p=digits;*p;++p) SendMessageW(field,WM_CHAR,*p,0);
            SendMessageW(field,WM_KEYDOWN,key,0);
            assert(GetFocus()==part[Slider] && !v.editing);
        };
        type(L"128",VK_RETURN);
        assert(wcslen(v.secret.text)==128 && IsWindowVisible(win));
        type(L"63",VK_ESCAPE);
        assert(wcslen(v.secret.text)==128);
        type(L"53",VK_RETURN);
        assert(wcslen(v.secret.text)==53);
        click(PhraseTab);
        type(L"15",VK_RETURN);
        assert(v.options.length[Phrase]==15);
        click(PinTab);
        type(L"12",VK_RETURN);
        assert(wcslen(v.secret.text)==12);
        hideWindow();
        memory("tray");
    }
    if (IsWindow(win)) DestroyWindow(win);
    GdiplusShutdown(token);
    puts("Native UI checks passed");
}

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
        paint(out,v,id);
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

int main(int argc,char** argv) {
    (void)&run;
    GdiplusStartupInput startup;
    ULONG_PTR token;
    assert(GdiplusStartup(&token,&startup,nullptr)==Ok);
    assert(create(GetModuleHandleW(nullptr)));
    v.hotkey=true;
    layout(true);
    v.dpi = 96;
    wcscpy(v.secret.text,L"F7kMt9RxvZ2hQb6Wp4YjTn8Da3Ncq5Ls");
    render(L"build/previews/random.png");
    click(Second);
    assert(v.options.symbols && Button_GetCheck(part[Second])==BST_CHECKED);
    SendMessageW(part[Slider],WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(334,19));
    SendMessageW(part[Slider],WM_LBUTTONUP,0,0);
    assert(wcslen(v.secret.text)==64);
    click(PhraseTab);
    assert(v.options.mode==Phrase && wcslen(v.secret.text)>=23);
    wcscpy(v.secret.text,L"coral-meadow-still-cabin-flute-paper");
    render(L"build/previews/phrase.png");
    click(PinTab);
    assert(v.options.mode==Pin && wcslen(v.secret.text)==6);
    wcscpy(v.secret.text,L"013758");
    render(L"build/previews/pin.png");
    click(RandomTab);
    assert(v.options.symbols && wcslen(v.secret.text)==64);
    v.dpi=144;
    wcscpy(v.secret.text,L"F7kMt9RxvZ2hQb6Wp4YjTn8Da3Ncq5Ls!a2G68ty@pT56?8x_ns4lkm56+D21!f2");
    render(L"build/previews/long.png");
    click(Close);
    assert(!v.secret.text[0]);
    if (argc==2 && !strcmp(argv[1],"--ci-clipboard")) {
        assert(GetEnvironmentVariableW(L"GITHUB_ACTIONS",nullptr,0));
        wcscpy(v.secret.text,L"LightKey test");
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
        assert(text && !wcscmp(text,L"LightKey test"));
        GlobalUnlock(data);
        CloseClipboard();
    }
    if (argc==2 && !strcmp(argv[1],"--window")) {
        v.dpi=GetDpiForWindow(win);
        v.options=Options{};
        showWindow();
        RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
        memory("visible");
        hideWindow();
        memory("tray");
    }
    if (IsWindow(win)) DestroyWindow(win);
    GdiplusShutdown(token);
    puts("Native UI checks passed");
}

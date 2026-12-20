#pragma once
#include <windows.h>
#include <cwchar>

namespace light {
inline bool putClipboardData(UINT format,const void* data,size_t bytes) {
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT,bytes);
    if (!mem) return false;
    if (auto p = GlobalLock(mem)) {
        memcpy(p,data,bytes);
        GlobalUnlock(mem);
        if (SetClipboardData(format,mem)) return true;
        if (auto stale = GlobalLock(mem)) {
            SecureZeroMemory(stale,bytes);
            GlobalUnlock(mem);
        }
    }
    GlobalFree(mem);
    return false;
}

inline bool copyPassword(HWND owner,const wchar_t* value) {
    const UINT exclude = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    const DWORD flag = 1;
    if (!*value || !exclude || !OpenClipboard(owner)) return false;
    // Win32 requires EmptyClipboard before replacing its contents in this transaction.
    const bool ok = EmptyClipboard() && putClipboardData(exclude,&flag,sizeof flag)
        && putClipboardData(CF_UNICODETEXT,value,(wcslen(value)+1)*sizeof(wchar_t));
    CloseClipboard();
    return ok;
}
}

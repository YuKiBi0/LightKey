#pragma once
#include <windows.h>
#include <cwchar>

// Use the clipboard owner and generation number together. Never read back a password.
class Clipboard {
    DWORD sequence{};
    ULONGLONG expires{};
    static constexpr UINT_PTR timerId = 42;
    static bool put(UINT format,const void* data,size_t bytes) {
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
public:
    bool copy(HWND owner,const wchar_t* value) {
        const UINT exclude = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
        const DWORD flag = 1;
        if (!*value || !exclude || !OpenClipboard(owner)) return false;
        bool ok = EmptyClipboard() && put(exclude,&flag,sizeof flag)
            && put(CF_UNICODETEXT,value,(wcslen(value)+1)*sizeof(wchar_t));
        if (ok) {
            sequence = GetClipboardSequenceNumber();
            expires = GetTickCount64()+30000;
            if (!sequence || !SetTimer(owner,timerId,30000,nullptr)) {
                EmptyClipboard();
                sequence = 0;
                ok = false;
            }
        }
        CloseClipboard();
        return ok;
    }
    void clear(HWND owner,bool immediate=false) {
        if (!sequence || (!immediate && GetTickCount64()<expires)) return;
        if (GetClipboardOwner()==owner && GetClipboardSequenceNumber()==sequence) {
            if (!OpenClipboard(owner)) {
                if (!immediate) SetTimer(owner,timerId,250,nullptr);
                return;
            }
            bool retry = GetClipboardOwner()==owner && GetClipboardSequenceNumber()==sequence && !EmptyClipboard();
            CloseClipboard();
            if (retry && !immediate) {SetTimer(owner,timerId,250,nullptr); return;}
        }
        sequence = 0;
        KillTimer(owner,timerId);
    }
};

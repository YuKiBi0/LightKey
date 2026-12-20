#pragma once
#include <windows.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <cwchar>
#include <algorithm>
#include "generator.h"

namespace ui {
using namespace light;
using namespace Gdiplus;
constexpr int width = 456;
enum Part { Panel, RandomTab, PhraseTab, PinTab, Preview, Slider, First, Second, Copy, Refresh, Close, Count };
struct Box { int x, y, w, h; };
constexpr Box bounds[] = {
    {0,0,width,388}, {28,64,132,36},{162,64,132,36},{296,64,132,36},
    {24,124,408,86}, {24,226,408,38}, {24,274,192,38}, {240,274,192,38},
    {24,318,264,46},{300,318,132,46},{396,12,36,36}
};
constexpr wchar_t labels[][16] = {
    L"LightKey",L"随机",L"易记",L"PIN",L"生成的密码",L"字符长度",
    L"数字",L"符号",L"复制密码",L"换一个",L"收起到托盘"
};
struct View {
    Options options;
    Secret secret;
    HICON icon{};
    int dpi = 96;
    bool hotkey = false;
    int px(int n) const { return MulDiv(n,dpi,96); }
    Box box(int id) const {
        auto b = bounds[id];
        if (options.mode == Pin) {
            if (id == Panel) b.h -= 44;
            if (id == Copy || id == Refresh) b.y -= 44;
        }
        return b;
    }
    bool& toggle(int id) {
        if (options.mode == Phrase) return id == First ? options.capitalize : options.suffix;
        return id == First ? options.digits : options.symbols;
    }
    const wchar_t* label(int id) const {
        if (id == First && options.mode == Phrase) return L"首字母大写";
        if (id == Second && options.mode == Phrase) return L"末尾加数字";
        if (id == Slider) return options.mode == Phrase ? L"单词数" : options.mode == Pin ? L"位数" : L"字符长度";
        return labels[id];
    }
};

constexpr DWORD white = 0xffffff, ink = 0x152641, muted = 0x53637b, blue = 0x0961db,
                line = 0xd8e0eb, tint = 0xf4f7fc, teal = 0x007682;
constexpr DWORD none = 0xffffffff;
inline Color color(DWORD c) { return Color(0xff000000 | c); }

class Canvas {
    HDC dc;
    const View& view;
    Graphics g;
public:
    Canvas(HDC d, const View& v) : dc(d), view(v), g(d) {
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.ScaleTransform(v.dpi/96.f,v.dpi/96.f);
    }
    void round(float x,float y,float w,float h,float r,DWORD bg,DWORD border=none,float weight=1) {
        GraphicsPath path;
        float d = r*2;
        path.AddArc(x,y,d,d,180,90);
        path.AddArc(x+w-d,y,d,d,270,90);
        path.AddArc(x+w-d,y+h-d,d,d,0,90);
        path.AddArc(x,y+h-d,d,d,90,90);
        path.CloseFigure();
        if (bg != none) { SolidBrush b(color(bg)); g.FillPath(&b,&path); }
        if (border != none) { Pen pen(color(border),weight); g.DrawPath(&pen,&path); }
    }
    void circle(int x,int y,int r,DWORD bg,DWORD border=none) {
        SolidBrush b(color(bg));
        g.FillEllipse(&b,x-r,y-r,2*r,2*r);
        if (border != none) { Pen p(color(border)); g.DrawEllipse(&p,x-r,y-r,2*r,2*r); }
    }
    void glyph(int id, int x, int y, DWORD c) {
        auto saved = g.Save();
        g.TranslateTransform(float(x),float(y));
        Pen p(color(c),1.65f);
        p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        auto seg = [&](int a,int b,int d,int e){g.DrawLine(&p,a,b,d,e);};
        switch(id) {
        case Close: seg(-5,-5,5,5); seg(-5,5,5,-5); break;
        case Copy:
            round(-7,-7,10,11,2,none,c,1.6f);
            round(-3,-3,10,11,2,blue,c,1.6f); break;
        case Refresh:
            g.DrawArc(&p,-7,-7,14,14,-29,285);
            seg(6,-8,6,-3); seg(6,-3,1,-3); break;
        case RandomTab:
            g.DrawBezier(&p,-7,-5,0,-5,-1,5,6,5);
            g.DrawBezier(&p,-7,5,0,5,-1,-5,6,-5);
            for (int k : {-5,5}) {seg(4,k-2,6,k); seg(4,k+2,6,k);}
            break;
        case PhraseTab:
            g.DrawArc(&p,-5,-8,10,10,55,250);
            seg(-3,1,-2,4); seg(3,1,2,4); seg(-2,4,2,4); seg(-1,7,1,7); break;
        case PinTab:
            seg(-2,-7,-4,7); seg(4,-7,2,7); seg(-6,-3,7,-3); seg(-7,3,6,3); break;
        }
        g.Restore(saved);
    }
    void text(const wchar_t* str,int x,int y,int size,DWORD c,int weight=400,
              bool centered=true,bool mono=false, int length=-1) {
        g.Flush(FlushIntentionSync);
        auto font = CreateFontW(-view.px(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,
            CLEARTYPE_QUALITY,DEFAULT_PITCH,mono ? L"Consolas" : L"Microsoft YaHei UI");
        auto old = SelectObject(dc,font);
        SetBkMode(dc,TRANSPARENT);
        if (length < 0) length = int(wcslen(str));
        SIZE ext{};
        GetTextExtentPoint32W(dc,str,length,&ext);
        int left = view.px(x) - (centered ? ext.cx/2 : 0);
        int top = view.px(y) - ext.cy/2;
        if (!mono) {
            SetTextColor(dc,RGB(c>>16,c>>8,c));
            TextOutW(dc,left,top,str,length);
        } else {
            for (int i = 0; i < length; ++i) {
                auto ch = str[i];
                DWORD tone = ch >= '0' && ch <= '9' ? blue :
                    (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ? ink : teal;
                SetTextColor(dc,RGB(tone>>16,tone>>8,tone));
                TextOutW(dc,left+i*ext.cx/length,top,str+i,1);
            }
        }
        SelectObject(dc,old);
        DeleteObject(font);
    }
    void preview() {
        round(1,1,405,83,12,0xf7faff,0xd8e5f8);
        auto str = view.secret.text;
        int n = int(wcslen(str));
        if (!n) {text(L"无法获取系统随机数，请重试",204,43,14,muted); return;}
        bool pin = view.options.mode == Pin;
        int rows = (n+32)/33;
        if (n > 99) rows = 3;
        int size = pin ? 29 : n <= 23 ? 24 : n <= 28 ? 22 : 19;
        if (rows > 1) size = rows == 3 ? 17 : 19;
        int start = 0;
        for (int row = 0; row < rows; ++row) {
            int count = (n-start + rows-row-1)/(rows-row);
            if (view.options.mode == Phrase && row+1 < rows) {
                for (int k = count+2; k >= count-5; --k) {
                    if (str[start+k-1] == '-' && k <= 33 && n-start-k <= 34*(rows-row-1)) {
                        count = k; break;
                    }
                }
            }
            text(str+start,204,43+(2*row-rows+1)*(rows==3?11:14),size,ink,600,true,true,count);
            start += count;
        }
    }
    void draw(int id, bool hot, bool down, bool focus) {
        int w = view.box(id).w, h = view.box(id).h;
        auto& o = view.options;
        if (id == Panel) {
            DrawIconEx(dc,view.px(24),view.px(16),view.icon,view.px(28),view.px(28),0,nullptr,DI_NORMAL);
            text(L"LightKey",62,29,18,ink,700,false);
            if (view.hotkey) {
                round(280,18,104,24,6,white,line);
                text(L"Ctrl + Alt + P",332,30,12,muted);
            }
            round(24,60,407,44,11,0xeff3f9);
        } else if (id >= RandomTab && id <= PinTab) {
            g.Clear(color(0xeff3f9));
            bool active = id == RandomTab+o.mode;
            if (active || hot) round(1,1,w-3,h-3,8,active ? white : 0xf7faff,active?line:none);
            DWORD c = active || hot ? blue : muted;
            glyph(id,48,18,c);
            text(labels[id],79,18,14,c,active?600:400);
        } else if (id == Preview) preview();
        else if (id == Slider) {
            text(view.label(id),0,19,14,ink,400,false);
            auto range = ranges[o.mode];
            int length = o.length[o.mode];
            int x = 91+MulDiv(243,length-range.min,range.max-range.min);
            round(91,17,243,4,2,line);
            if (x > 91) round(91,17,x-91,4,2,blue);
            if (hot || down) circle(x,19,13,0xe1edff);
            circle(x,19,9,blue);
            circle(x,19,6,white);
            round(355,3,51,31,8,white,line);
            wchar_t val[8];
            swprintf(val,8,L"%d",length);
            text(val,381,19,14,ink,600);
        } else if (id == First || id == Second) {
            bool on = id == First ? (o.mode == Phrase ? o.capitalize : o.digits) :
                                    (o.mode == Phrase ? o.suffix : o.symbols);
            text(view.label(id),0,18,14,ink,400,false);
            round(w-41,7,40,22,11,on ? (hot ? 0x054cbb : blue) : (hot ? 0x798aa1 : 0x9aa9bc));
            circle(on ? w-12 : w-30,18,8,white);
        } else if (id == Copy || id == Refresh) {
            bool primary = id == Copy;
            DWORD bg = primary ? (down?0x0345a5:hot?0x0054c4:blue) : (down?0xe1edff:hot?tint:white);
            DWORD c = primary ? white : blue;
            round(1,1,w-3,h-3,10,bg,primary?bg:0xacc8ed);
            glyph(id,w/2-(primary?36:29),h/2,c);
            text(labels[id],w/2+12,h/2,15,c,600);
        } else if (id == Close) {
            if (hot) round(1,1,w-2,h-2,8,tint);
            glyph(id,18,18,muted);
        }
        if (focus) round(2,2,w-5,h-5,7,none,id==Copy?white:blue,1.5);
    }
};

inline void paint(HDC target,const View& v,int id,bool hot=false,bool down=false,bool focus=false) {
    auto box = v.box(id);
    int w = v.px(box.w), h = v.px(box.h);
    HDC dc = CreateCompatibleDC(target);
    HBITMAP buf = CreateCompatibleBitmap(target,w,h);
    auto previous = SelectObject(dc,buf);
    PatBlt(dc,0,0,w,h,WHITENESS);
    {
        Canvas canvas(dc,v);
        canvas.draw(id,hot,down,focus);
    }
    BitBlt(target,0,0,w,h,dc,0,0,SRCCOPY);
    SelectObject(dc,previous);
    DeleteObject(buf);
    DeleteDC(dc);
}
}

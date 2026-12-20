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
enum Part { Panel, RandomTab, PhraseTab, PinTab, Preview, Slider, Length, First, Second, Copy, Refresh, Close, Count };
struct Box { int x, y, w, h; };
constexpr Box bounds[] = {
    {0,0,width,352}, {28,28,116,36},{146,28,116,36},{264,28,116,36},
    {24,88,408,86}, {24,186,348,38}, {383,195,43,20}, {24,230,192,38}, {240,230,192,38},
    {24,282,264,46},{300,282,132,46},{396,28,36,36}
};
constexpr wchar_t labels[][16] = {
    L"",L"随机",L"易记",L"PIN",L"生成的密码",L"字符长度",L"",
    L"数字",L"符号",L"复制密码",L"换一个",L"收起到托盘"
};
struct View {
    Options options;
    Secret secret;
    HICON icon{};
    int dpi = 96;
    bool hotkey = false, editing = false;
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

// Tinta Paper, light variant. RGB values are independent of Windows COLORREF.
constexpr DWORD paper = 0xf5f1e8, panel = 0xe6e2d9, overlay = 0xfaf7f0, subtle = 0xede5d8;
constexpr DWORD ink = 0x2b2219, muted = 0x6b6155, disabled = 0x9b9184, line = 0xd8d1c5;
constexpr DWORD accent = 0xb05336, hover = 0xddd7cc, pressed = 0xd2cbbf;
constexpr DWORD number = 0x9e5a1e, punctuation = 0x6e6458;
constexpr DWORD accentHover = 0xa44a2d, accentPressed = 0x893e28, halo = 0xebd9cd;
constexpr DWORD none = 0xffffffff;
inline Color color(DWORD c) { return Color(0xff000000 | c); }

class Canvas {
    HDC dc;
    const View& view;
    Graphics g;
public:
    Canvas(HDC d, const View& v) : dc(d), view(v), g(d) {
        g.Clear(color(paper));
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
    void glyph(int id, int x, int y, DWORD c, DWORD bg=paper) {
        auto saved = g.Save();
        g.TranslateTransform(float(x),float(y));
        Pen p(color(c),1.65f);
        p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        auto seg = [&](int a,int b,int d,int e){g.DrawLine(&p,a,b,d,e);};
        switch(id) {
        case Close: seg(-5,-5,5,5); seg(-5,5,5,-5); break;
        case Copy:
            round(-7,-7,10,11,2,none,c,1.6f);
            round(-3,-3,10,11,2,bg,c,1.6f); break;
        case Refresh:
            g.DrawArc(&p,-7,-7,14,14,15,317);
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
                DWORD tone = ch >= '0' && ch <= '9' ? number :
                    (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ? ink : punctuation;
                SetTextColor(dc,RGB(tone>>16,tone>>8,tone));
                TextOutW(dc,left+i*ext.cx/length,top,str+i,1);
            }
        }
        SelectObject(dc,old);
        DeleteObject(font);
    }
    void preview() {
        round(1,1,405,83,12,overlay,line);
        auto str = view.secret.text;
        int n = int(wcslen(str));
        if (!n) {text(L"无法获取系统随机数，请重试",204,43,14,muted); return;}
        bool pin = view.options.mode == Pin;
        int rows = std::min(4,(n+32)/33);
        int size = pin ? 29 : n <= 23 ? 24 : n <= 28 ? 22 : 19;
        if (rows > 1) size = rows == 4 ? (n>132 ? 15 : 16) : rows == 3 ? 17 : 19;
        int maxCols = rows == 4 ? 40 : rows == 3 ? 36 : 33;
        int halfStep = rows == 4 ? 9 : rows == 3 ? 11 : 14;
        int start = 0;
        for (int row = 0; row < rows; ++row) {
            int count = (n-start + rows-row-1)/(rows-row);
            if (view.options.mode == Phrase && row+1 < rows) {
                for (int k = std::min(count+3,maxCols); k >= std::max(1,count-6); --k) {
                    if (str[start+k-1] == '-' && n-start-k <= maxCols*(rows-row-1)) {
                        count = k; break;
                    }
                }
            }
            text(str+start,204,43+(2*row-rows+1)*halfStep,size,ink,600,true,true,count);
            start += count;
        }
    }
    void draw(int id, bool hot, bool down, bool focus) {
        int w = view.box(id).w, h = view.box(id).h;
        auto& o = view.options;
        if (id == Panel) {
            round(24,24,359,44,11,panel);
            round(379,189,51,31,8,overlay,view.editing?accent:line,view.editing?1.5f:1.f);
        } else if (id >= RandomTab && id <= PinTab) {
            g.Clear(color(panel));
            bool active = id == RandomTab+o.mode;
            if (active || hot) round(1,1,w-3,h-3,8,active ? paper : (down ? pressed : hover),active?line:none);
            DWORD c = active || hot ? accentHover : muted;
            glyph(id,40,18,c);
            text(labels[id],71,18,14,c,active?600:400);
        } else if (id == Preview) preview();
        else if (id == Slider) {
            text(view.label(id),0,19,14,ink,400,false);
            auto range = ranges[o.mode];
            int length = o.length[o.mode];
            int x = 91+MulDiv(243,length-range.min,range.max-range.min);
            round(91,17,243,4,2,line);
            if (x > 91) round(91,17,x-91,4,2,accent);
            if (hot || down) circle(x,19,13,halo);
            circle(x,19,9,accent);
            circle(x,19,6,overlay);
        } else if (id == First || id == Second) {
            bool on = id == First ? (o.mode == Phrase ? o.capitalize : o.digits) :
                                    (o.mode == Phrase ? o.suffix : o.symbols);
            text(view.label(id),0,18,14,ink,400,false);
            round(w-41,7,40,22,11,on ? (hot ? accentHover : accent) : (hot ? muted : disabled));
            circle(on ? w-12 : w-30,18,8,overlay);
        } else if (id == Copy || id == Refresh) {
            bool primary = id == Copy;
            DWORD bg = primary ? (down?accentPressed:hot?accentHover:accent) : (down?pressed:hot?hover:subtle);
            DWORD c = primary ? overlay : accentHover;
            round(1,1,w-3,h-3,10,bg,primary?bg:line);
            glyph(id,w/2-(primary?36:29),h/2,c,bg);
            text(labels[id],w/2+12,h/2,15,c,600);
        } else if (id == Close) {
            if (hot) round(1,1,w-2,h-2,8,down?pressed:hover);
            glyph(id,18,18,muted);
        }
        if (focus) round(2,2,w-5,h-5,7,none,id==Copy?overlay:accent,1.5);
    }
};

inline void paint(HDC target,const View& v,int id,bool hot=false,bool down=false,bool focus=false) {
    auto box = v.box(id);
    int w = v.px(box.w), h = v.px(box.h);
    HDC dc = CreateCompatibleDC(target);
    HBITMAP buf = CreateCompatibleBitmap(target,w,h);
    auto previous = SelectObject(dc,buf);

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

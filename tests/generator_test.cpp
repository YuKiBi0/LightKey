#include "generator.h"
#include <cassert>
#include <initializer_list>
#include <cwchar>
#include <cstdio>
#include <cstring>

using namespace light;
int main() {
    Options o;
    Secret s;
    for (auto mode : {Random, Phrase, Pin}) {
        o.mode = mode;
        for (int len = ranges[mode].min; len <= ranges[mode].max; ++len) {
            o.length[mode] = len;
            for (int flags = 0; flags < 4; ++flags) {
                o.digits = o.capitalize = flags & 1;
                o.symbols = o.suffix = flags & 2;
                for (int trial = 0; trial < 48; ++trial) {
                    assert(generate(o, s));
                    int lower = 0, upper = 0, digits = 0, symbols = 0;
                    for (auto p = s.text; *p; ++p) {
                        if (*p >= L'a' && *p <= L'z') ++lower;
                        else if (*p >= L'A' && *p <= L'Z') ++upper;
                        else if (*p >= L'0' && *p <= L'9') ++digits;
                        else { assert(wcschr(L"!@#$%&*+-=?_",*p)); ++symbols; }
                    }
                    if (mode != Phrase) assert(wcslen(s.text) == size_t(len));
                    if (mode == Pin) assert(digits == len);
                    if (mode == Random) {
                        assert(lower && upper && (digits>0)==o.digits && (symbols>0)==o.symbols);
                    }
                    if (mode == Phrase) {
                        assert(lower && upper == (o.capitalize ? len : 0) && symbols >= len-1);
                        assert(digits == int(o.suffix) && wcslen(s.text) <= size_t(len * (maxWordLength + 1)));
                    }
                }
            }
        }
    }
    o = Options{};
    assert(!generate(o,s,[](unsigned char*, unsigned long){return false;}));
    for (auto ch : s.text) assert(!ch);
    o.mode = Pin;
    assert(generate(o,s,[](unsigned char* p, unsigned long n){
        memset(p,0,n); p[n-1]=p[n-2]=255; return true;
    }));
    assert(!wcscmp(s.text,L"000000"));
    for (auto mode : {Random, Phrase, Pin}) {
        o.mode = mode;
        for (int invalid : {ranges[mode].min-1, ranges[mode].max+1}) {
            o.length[mode] = invalid;
            assert(!generate(o,s) && !s.text[0]);
        }
    }
    o.mode = Phrase;
    o.length[Phrase] = 15;
    o.suffix = true;
    assert(generate(o,s,[](unsigned char* p,unsigned long n) {
        // Index 2 is "abdominal", a nine-character word.
        memset(p,0,n);
        for (unsigned long i=0;i<n;i+=2) p[i]=2;
        return true;
    }));
    assert(wcslen(s.text)==150 && s.text[149]=='2');
    puts("Generator checks passed");
}

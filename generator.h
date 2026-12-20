#pragma once
namespace light {
enum Mode { Random, Phrase, Pin };
struct Range { int min, max; };
constexpr Range ranges[] = {{8,64},{6,10},{4,12}};
struct Options {
    Mode mode = Random;
    int length[3] = {32,6,6};
    bool digits = true, symbols = false;
    bool capitalize = false, suffix = false;
};
struct Secret {
    wchar_t text[104]{};
    Secret() = default;
    Secret(const Secret&) = delete;
    Secret& operator=(const Secret&) = delete;
    void clear();
    ~Secret() { clear(); }
};
using Fill = bool (*)(unsigned char*, unsigned long);
bool systemRandom(unsigned char*, unsigned long);
bool generate(const Options&, Secret&, Fill = systemRandom);
}

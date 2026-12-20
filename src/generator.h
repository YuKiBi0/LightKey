#pragma once
namespace light {
enum Mode { Random, Phrase, Pin };
struct Range { int min, max; };
constexpr Range ranges[] = {{8,128},{6,15},{4,12}};
constexpr int maxWordLength = 9;
// Each word gets a separator, except the last which may have one trailing digit.
constexpr int maxPhraseLength = ranges[Phrase].max * (maxWordLength + 1);
static_assert(maxPhraseLength >= ranges[Random].max && maxPhraseLength >= ranges[Pin].max);
struct Options {
    Mode mode = Random;
    int length[3] = {32,6,6};
    bool digits = true, symbols = false;
    bool capitalize = false, suffix = false;
};
struct Secret {
    wchar_t text[maxPhraseLength + 1]{};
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

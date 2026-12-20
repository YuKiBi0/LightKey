#include "generator.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <cstdint>

namespace light {
namespace {
constexpr char words[][maxWordLength + 1] = {
#include "words.inc"
};
static_assert(sizeof words / sizeof *words == 7776);
constexpr wchar_t alphabet[] =
    L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!@#$%&*+-=?_";
constexpr int specials = sizeof(alphabet)/sizeof(*alphabet) - 1 - 62;

struct RandomSource {
    Fill fill;
    uint16_t pool[64]{};
    size_t left = 0;
    ~RandomSource() { SecureZeroMemory(pool, sizeof pool); }

    bool pick(int count, int& result) {
        const int limit = 65536 - 65536 % count;
        for (;;) {
            if (!left) {
                if (!fill(reinterpret_cast<unsigned char*>(pool), sizeof pool)) return false;
                left = sizeof pool / sizeof *pool;
            }
            const int n = pool[--left];
            if (n < limit) { result = n % count; return true; }
        }
    }
};

bool compose(const Options& o, wchar_t* dest, RandomSource& rng) {
    int i = 0;
    const int length = o.length[o.mode];
    if (o.mode == Phrase) {
        for (int j = 0; j < length; ++j) {
            if (!rng.pick(7776, i)) return false;
            if (j) *dest++ = L'-';
            const char* word = words[i];
            if (o.capitalize) *dest++ = *word++ - 'a' + 'A';
            while (*word) *dest++ = *word++;
        }
        if (o.suffix) {
            if (!rng.pick(10, i)) return false;
            *dest++ = L'0' + i;
        }
        return true;
    }
    if (o.mode == Pin) {
        for (int j = 0; j < length; ++j) {
            if (!rng.pick(10, i)) return false;
            dest[j] = L'0' + i;
        }
        return true;
    }
    const int count = 52 + (o.digits ? 10 : 0) + (o.symbols ? specials : 0);
    // Reject the whole candidate when a required class is missing.
    for (;;) {
        int seen = 0;
        for (int j = 0; j < length; ++j) {
            if (!rng.pick(count, i)) return false;
            if (!o.digits && i >= 52) i += 10;
            dest[j] = alphabet[i];
            seen |= i < 26 ? 1 : i < 52 ? 2 : i < 62 ? 4 : 8;
        }
        if (seen == (3 | (o.digits ? 4 : 0) | (o.symbols ? 8 : 0))) return true;
    }
}
}
void Secret::clear() { SecureZeroMemory(text, sizeof text); }
bool systemRandom(unsigned char* data, unsigned long size) {
    return BCryptGenRandom(nullptr, data, size, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
}
bool generate(const Options& o, Secret& out, Fill fill) {
    out.clear();
    if (o.mode < Random || o.mode > Pin || o.length[o.mode] < ranges[o.mode].min ||
        o.length[o.mode] > ranges[o.mode].max) return false;
    RandomSource rng{fill};
    if (compose(o, out.text, rng)) return true;
    out.clear();
    return false;
}
}

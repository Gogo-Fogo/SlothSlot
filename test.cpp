// Host tests for the pure logic. build.py runs these before every build.
#include "settings/sha256.h"
#include "settings/lumaconfig.h"
#include <cstdio>
#include <cstring>
#undef NDEBUG
#include <cassert>
void hash() {
    auto hex = [](const char* text) {
        uint8_t d[32];
        Sha256 s;
        sha256Init(&s);
        size_t n = strlen(text);
        for (size_t i = 0; i < n; i += 7) sha256Update(&s, text + i, n - i < 7 ? n - i : 7);  // odd chunks
        sha256Final(&s, d);
        static char out[65];
        for (int i = 0; i < 32; i++) sprintf(out + 2 * i, "%02x", d[i]);
        return (const char*)out;
    };
    assert(!strcmp(hex(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    assert(!strcmp(hex("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    assert(!strcmp(hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
                   "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
}
void config() {
    const char* good = "[boot]\nautoboot_mode = 0\n\n[options]\nenable_external_firm_and_modules = 1\r\n"
                       "enable_game_patching = 1\n";
    assert(lumaFlag(good, "enable_external_firm_and_modules") == 1);
    assert(lumaFlag(good, "enable_game_patching") == 1);
    assert(lumaFlag("enable_game_patching = 0\n", "enable_game_patching") == 0);
    assert(lumaFlag("enable_game_patching=1", "enable_game_patching") == 1);
    assert(lumaFlag("; enable_game_patching = 1\n", "enable_game_patching") == -1);
    assert(lumaFlag("xenable_game_patching = 1\n", "enable_game_patching") == -1);
    assert(lumaFlag("", "enable_game_patching") == -1);
}
int main() {
    hash();
    config();
    puts("SHA-256 and Luma config checks passed.");
    return 0;
}

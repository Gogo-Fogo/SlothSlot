// Host tests for the pure logic. build.py runs these before every build.
#include "settings/sha256.h"
#include "settings/lumaconfig.h"
#include "settings/ipspatch.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>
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

void ips() {
    auto mkRec = [](uint32_t off, std::initializer_list<uint8_t> bytes) {
        std::vector<uint8_t> r;
        r.push_back((off >> 16) & 0xFF);
        r.push_back((off >> 8) & 0xFF);
        r.push_back(off & 0xFF);
        uint16_t n = (uint16_t)bytes.size();
        r.push_back((n >> 8) & 0xFF);
        r.push_back(n & 0xFF);
        r.insert(r.end(), bytes.begin(), bytes.end());
        return r;
    };
    auto mkRle = [](uint32_t off, uint16_t count, uint8_t val) {
        return std::vector<uint8_t>{
            (uint8_t)((off >> 16) & 0xFF), (uint8_t)((off >> 8) & 0xFF), (uint8_t)(off & 0xFF),
            0, 0, (uint8_t)((count >> 8) & 0xFF), (uint8_t)(count & 0xFF), val
        };
    };
    auto mkIps = [](std::initializer_list<std::vector<uint8_t>> recs) {
        std::vector<uint8_t> out = {'P', 'A', 'T', 'C', 'H'};
        for (auto& r : recs) out.insert(out.end(), r.begin(), r.end());
        out.insert(out.end(), {'E', 'O', 'F'});
        return out;
    };

    auto ours = mkIps({mkRec(0x0F2BC0, {1, 2, 3, 4}), mkRec(0x205D10, {0xAA, 0xBB, 0xCC, 0xDD})});
    auto other = mkIps({mkRec(0x0EF0BC, {9, 9, 9, 9}), mkRle(0x205174, 8, 0xEE)});
    auto clashHook = mkIps({mkRec(0x0F2BC0, {5, 6, 7, 8})});
    auto clashRle = mkIps({mkRle(0x205D0E, 4, 0x11)});
    auto partial = mkIps({mkRec(0x0F2BC0, {1, 2, 3, 4}), mkRec(0x0EF0BC, {9, 9, 9, 9})});
    auto adjacent = mkIps({mkRec(0x205D0C, {7, 7, 7, 7}), mkRec(0x205D14, {8, 8, 8, 8})});
    auto empty = mkIps({});
    auto badTrailing = other;
    badTrailing.push_back(0x00);
    auto badMagic = std::vector<uint8_t>{'X', 'A', 'T', 'C', 'H', 'E', 'O', 'F'};
    auto badTrunc = std::vector<uint8_t>{'P', 'A', 'T', 'C', 'H', 0, 0, 1, 0, 4, 1, 2};

    uint8_t* out = nullptr;
    size_t outLen = 0;

    // Exact match.
    assert(ipsAnalyze(ours.data(), ours.size(), ours.data(), ours.size(), &out, &outLen) == IPS_SAME);
    assert(out == nullptr && outLen == 0);

    // Merge with non-overlapping patch (including RLE), verify merged detection and exact unmerge round-trip.
    assert(ipsAnalyze(other.data(), other.size(), ours.data(), ours.size(), &out, &outLen) == IPS_MERGEABLE);
    assert(out != nullptr && outLen > 0);
    std::vector<uint8_t> merged(out, out + outLen);
    free(out);
    assert(ipsAnalyze(merged.data(), merged.size(), ours.data(), ours.size(), &out, &outLen) == IPS_MERGED);
    assert(out != nullptr && outLen == other.size() && memcmp(out, other.data(), other.size()) == 0);
    free(out);

    // Adjacent (touching boundary, not overlapping) is allowed.
    assert(ipsAnalyze(adjacent.data(), adjacent.size(), ours.data(), ours.size(), &out, &outLen) == IPS_MERGEABLE);
    free(out);

    // Empty valid IPS is mergeable.
    assert(ipsAnalyze(empty.data(), empty.size(), ours.data(), ours.size(), &out, &outLen) == IPS_MERGEABLE);
    free(out);

    // Conflicts: hook byte clash, RLE overlap, partial match.
    assert(ipsAnalyze(clashHook.data(), clashHook.size(), ours.data(), ours.size(), &out, &outLen) == IPS_CONFLICT);
    assert(out == nullptr);
    assert(ipsAnalyze(clashRle.data(), clashRle.size(), ours.data(), ours.size(), &out, &outLen) == IPS_CONFLICT);
    assert(out == nullptr);
    assert(ipsAnalyze(partial.data(), partial.size(), ours.data(), ours.size(), &out, &outLen) == IPS_CONFLICT);
    assert(out == nullptr);

    // Invalid IPS files are rejected safely.
    assert(ipsAnalyze(badTrailing.data(), badTrailing.size(), ours.data(), ours.size(), &out, &outLen) == IPS_INVALID);
    assert(ipsAnalyze(badMagic.data(), badMagic.size(), ours.data(), ours.size(), &out, &outLen) == IPS_INVALID);
    assert(ipsAnalyze(badTrunc.data(), badTrunc.size(), ours.data(), ours.size(), &out, &outLen) == IPS_INVALID);

    // Valid input at the size limit must be rejected if the result cannot be read back.
    auto large = empty;
    auto padding = mkRle(0x100, 1, 0);
    large.resize(IPS_MAX_FILE_SIZE - 3);
    for (size_t pos = 5; pos < large.size(); pos += padding.size())
        memcpy(large.data() + pos, padding.data(), padding.size());
    large.insert(large.end(), {'E', 'O', 'F'});
    assert(ipsAnalyze(large.data(), large.size(), ours.data(), ours.size(), &out, &outLen) == IPS_INVALID);
    assert(out == nullptr && outLen == 0);
}

int main() {
    hash();
    config();
    ips();
    puts("SHA-256, Luma config and IPS merge checks passed.");
    return 0;
}

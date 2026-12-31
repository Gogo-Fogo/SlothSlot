#pragma once
// Pure IPS parser, overlap detector, merger and unmerger for Luma3DS code.ips patches.
// Header-only so both settings/installer.c (3DS) and test.cpp (host) share the same logic.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define IPS_MAX_FILE_SIZE (256u * 1024u)

typedef struct {
    uint32_t offset;
    uint32_t size;       // expanded length (> 0)
    bool rle;
    const uint8_t* data; // points into the source buffer (for !rle)
    uint8_t value;       // fill byte (for rle)
    size_t rawStart;     // byte offset of the record inside the source IPS
    size_t rawLen;       // encoded byte length of the record inside the source IPS
} IpsRecord;

typedef struct {
    IpsRecord* items;
    size_t count;
} IpsList;

typedef enum {
    IPS_SAME,       // existing patch matches our patch (exact or logically identical, nothing else)
    IPS_MERGED,     // existing patch contains our patch plus other non-overlapping records
    IPS_MERGEABLE,  // existing patch is valid IPS and completely disjoint from our patch
    IPS_CONFLICT,   // existing patch overlaps our patch with different bytes (or partial match)
    IPS_INVALID,    // existing patch is malformed or exceeds IPS_MAX_FILE_SIZE
} IpsRelation;

static inline void ipsFree(IpsList* list) {
    free(list->items);
    list->items = NULL;
    list->count = 0;
}

static inline uint32_t ipsReadBe24(const uint8_t* p) {
    return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | (uint32_t)p[2];
}

static inline uint32_t ipsReadBe16(const uint8_t* p) {
    return ((uint32_t)p[0] << 8) | (uint32_t)p[1];
}

static inline bool ipsParse(const uint8_t* buf, size_t len, IpsList* out) {
    out->items = NULL;
    out->count = 0;
    if (!buf || len < 8 || len > IPS_MAX_FILE_SIZE) return false;
    if (memcmp(buf, "PATCH", 5) != 0) return false;

    size_t cap = 0;
    size_t pos = 5;
    for (;;) {
        if (pos + 3 > len) { ipsFree(out); return false; }
        if (memcmp(buf + pos, "EOF", 3) == 0) {
            if (pos + 3 != len) { ipsFree(out); return false; }  // reject trailing bytes / truncate ext
            return true;
        }
        if (pos + 5 > len) { ipsFree(out); return false; }
        size_t rawStart = pos;
        uint32_t offset = ipsReadBe24(buf + pos);
        uint32_t size = ipsReadBe16(buf + pos + 3);
        pos += 5;
        IpsRecord rec;
        memset(&rec, 0, sizeof(rec));
        rec.offset = offset;
        rec.rawStart = rawStart;
        if (size == 0) {
            if (pos + 3 > len) { ipsFree(out); return false; }
            uint32_t rleSize = ipsReadBe16(buf + pos);
            if (rleSize == 0) { ipsFree(out); return false; }
            rec.rle = true;
            rec.size = rleSize;
            rec.value = buf[pos + 2];
            pos += 3;
        } else {
            if (size > len - pos) { ipsFree(out); return false; }
            rec.rle = false;
            rec.size = size;
            rec.data = buf + pos;
            pos += size;
        }
        rec.rawLen = pos - rawStart;
        if (out->count == cap) {
            size_t newCap = cap ? cap * 2 : 8;
            IpsRecord* next = (IpsRecord*)realloc(out->items, newCap * sizeof(IpsRecord));
            if (!next) { ipsFree(out); return false; }
            out->items = next;
            cap = newCap;
        }
        out->items[out->count++] = rec;
    }
}

static inline bool ipsRangesOverlap(const IpsRecord* a, const IpsRecord* b) {
    return a->offset < b->offset + b->size && b->offset < a->offset + a->size;
}

static inline uint8_t ipsByteAt(const IpsRecord* r, uint32_t index) {
    return r->rle ? r->value : r->data[index];
}

static inline bool ipsSameRecord(const IpsRecord* a, const IpsRecord* b) {
    if (a->offset != b->offset || a->size != b->size) return false;
    if (!a->rle && !b->rle) return memcmp(a->data, b->data, a->size) == 0;
    if (a->rle && b->rle) return a->value == b->value;
    for (uint32_t i = 0; i < a->size; i++)
        if (ipsByteAt(a, i) != ipsByteAt(b, i)) return false;
    return true;
}

static inline bool ipsBuildMerged(const uint8_t* existing, const IpsList* existingList,
                                  const uint8_t* patch, const IpsList* patchList,
                                  uint8_t** outBuf, size_t* outLen) {
    size_t total = 8;  // "PATCH" + "EOF"
    for (size_t i = 0; i < existingList->count; i++) total += existingList->items[i].rawLen;
    for (size_t i = 0; i < patchList->count; i++) total += patchList->items[i].rawLen;
    uint8_t* buf = (uint8_t*)malloc(total);
    if (!buf) return false;
    size_t pos = 0;
    memcpy(buf + pos, "PATCH", 5);
    pos += 5;
    for (size_t i = 0; i < existingList->count; i++) {
        memcpy(buf + pos, existing + existingList->items[i].rawStart, existingList->items[i].rawLen);
        pos += existingList->items[i].rawLen;
    }
    for (size_t i = 0; i < patchList->count; i++) {
        memcpy(buf + pos, patch + patchList->items[i].rawStart, patchList->items[i].rawLen);
        pos += patchList->items[i].rawLen;
    }
    memcpy(buf + pos, "EOF", 3);
    *outBuf = buf;
    *outLen = total;
    return true;
}

static inline bool ipsBuildWithout(const uint8_t* existing, const IpsList* existingList,
                                   const uint8_t* dropFlags,
                                   uint8_t** outBuf, size_t* outLen) {
    size_t total = 8;
    for (size_t i = 0; i < existingList->count; i++)
        if (!dropFlags[i]) total += existingList->items[i].rawLen;
    uint8_t* buf = (uint8_t*)malloc(total);
    if (!buf) return false;
    size_t pos = 0;
    memcpy(buf + pos, "PATCH", 5);
    pos += 5;
    for (size_t i = 0; i < existingList->count; i++) {
        if (dropFlags[i]) continue;
        memcpy(buf + pos, existing + existingList->items[i].rawStart, existingList->items[i].rawLen);
        pos += existingList->items[i].rawLen;
    }
    memcpy(buf + pos, "EOF", 3);
    *outBuf = buf;
    *outLen = total;
    return true;
}

// Compare an existing code.ips against our patch.
// - For IPS_MERGEABLE: if outBuf != NULL, allocates the combined IPS (existing records + our records).
// - For IPS_MERGED:    if outBuf != NULL, allocates the existing IPS with only our records stripped.
// - For all other return values, *outBuf is set to NULL and *outLen to 0.
static inline IpsRelation ipsAnalyze(const uint8_t* existing, size_t existingLen,
                                     const uint8_t* patch, size_t patchLen,
                                     uint8_t** outBuf, size_t* outLen) {
    if (outBuf) *outBuf = NULL;
    if (outLen) *outLen = 0;

    if (existing && patch && existingLen == patchLen && memcmp(existing, patch, patchLen) == 0)
        return IPS_SAME;

    IpsList el, pl;
    if (!ipsParse(patch, patchLen, &pl) || pl.count == 0) {
        ipsFree(&pl);
        return IPS_INVALID;
    }
    if (!ipsParse(existing, existingLen, &el)) {
        ipsFree(&pl);
        return IPS_INVALID;
    }

    // Compare every existing record against our patch records.
    uint8_t* isOurs = el.count ? (uint8_t*)calloc(el.count, 1) : NULL;
    uint8_t* found = (uint8_t*)calloc(pl.count, 1);
    if ((el.count && !isOurs) || !found) {
        free(isOurs);
        free(found);
        ipsFree(&el);
        ipsFree(&pl);
        return IPS_INVALID;
    }

    bool anyConflict = false;
    size_t matchedCount = 0;
    size_t otherCount = 0;
    for (size_t i = 0; i < el.count; i++) {
        bool matched = false;
        for (size_t j = 0; j < pl.count; j++) {
            if (ipsSameRecord(&el.items[i], &pl.items[j])) {
                isOurs[i] = 1;
                found[j] = 1;
                matched = true;
                break;
            }
        }
        if (matched) {
            matchedCount++;
            continue;
        }
        otherCount++;
        for (size_t j = 0; j < pl.count; j++) {
            if (ipsRangesOverlap(&el.items[i], &pl.items[j])) {
                anyConflict = true;
                break;
            }
        }
    }

    size_t foundCount = 0;
    for (size_t j = 0; j < pl.count; j++)
        if (found[j]) foundCount++;

    IpsRelation rel;
    if (anyConflict) {
        rel = IPS_CONFLICT;
    } else if (foundCount == pl.count) {
        rel = otherCount == 0 ? IPS_SAME : IPS_MERGED;
        if (rel == IPS_MERGED && outBuf && outLen) {
            if (!ipsBuildWithout(existing, &el, isOurs, outBuf, outLen)) rel = IPS_INVALID;
        }
    } else if (matchedCount == 0) {
        // The installer must be able to read the combined file back and uninstall our records.
        rel = existingLen + patchLen - 8 <= IPS_MAX_FILE_SIZE ? IPS_MERGEABLE : IPS_INVALID;
        if (rel == IPS_MERGEABLE && outBuf && outLen) {
            if (!ipsBuildMerged(existing, &el, patch, &pl, outBuf, outLen)) rel = IPS_INVALID;
        }
    } else {
        rel = IPS_CONFLICT;  // partial match: refuse to guess
    }

    free(isOurs);
    free(found);
    ipsFree(&el);
    ipsFree(&pl);
    return rel;
}

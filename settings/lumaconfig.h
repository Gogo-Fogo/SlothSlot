#pragma once
/* Read one "key = value" flag from Luma's /luma/config.ini text.
   Returns the digit value (0 or 1), or -1 when the key is missing. */
#include <string.h>
static inline int lumaFlag(const char* text, const char* key) {
    size_t n = strlen(key);
    for (const char* line = text; *line;) {
        while (*line == ' ' || *line == '\t') line++;
        if (!strncmp(line, key, n)) {
            const char* p = line + n;
            while (*p == ' ' || *p == '\t') p++;
            if (*p == '=') {
                p++;
                while (*p == ' ' || *p == '\t') p++;
                if (*p >= '0' && *p <= '9') return *p - '0';
            }
        }
        const char* next = strchr(line, '\n');
        if (!next) break;
        line = next + 1;
    }
    return -1;
}

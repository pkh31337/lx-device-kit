// SPDX-License-Identifier: Apache-2.0
#include "record_names.h"
#include <stdio.h>

static int lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

// The time in front of a name: "yyMMdd_HHmmss_" or "yyMMdd_HHmmss~_". Returns how long it is
// (0: none) and the six numbers; *after says whether the "~" was there.
static size_t name_prefix(const char *name, int v[6], int *after)
{
    size_t i = 0;
    for (int part = 0; part < 2; part++) {
        for (int k = 0; k < 3; k++, i += 2) {
            if (name[i] < '0' || name[i] > '9' || name[i + 1] < '0' || name[i + 1] > '9') {
                return 0;
            }
            v[part * 3 + k] = (name[i] - '0') * 10 + (name[i + 1] - '0');
        }
        if (part == 0) {
            if (name[i] != '_') {
                return 0;
            }
            i++;
        }
    }
    *after = name[i] == '~';
    if (*after) {
        i++;
    }
    return name[i] == '_' ? i + 1 : 0;
}

long card_file_number(const char *name)
{
    static const char head[] = "badge_", tail[] = ".opus";
    int v[6], after;
    name += name_prefix(name, v, &after);
    size_t i = 0;
    for (; i < sizeof(head) - 1; i++) {
        if (lower((unsigned char)name[i]) != head[i]) {
            return -1;
        }
    }
    long n = 0;
    size_t digits = 0;
    for (; name[i] >= '0' && name[i] <= '9'; i++, digits++) {
        if (digits >= 9) {
            return -1;
        }
        n = n * 10 + (name[i] - '0');
    }
    if (digits == 0) {
        return -1;
    }
    for (size_t k = 0; k < sizeof(tail) - 1; k++, i++) {
        if (lower((unsigned char)name[i]) != tail[k]) {
            return -1;
        }
    }
    return name[i] == '\0' ? n : -1;
}

size_t card_make_name(char *out, size_t room, uint32_t number, int kind,
                      int year, int month, int day, int hour, int minute, int second)
{
    int n;
    if (kind == CARD_TIME_START || kind == CARD_TIME_AFTER) {
        n = snprintf(out, room, "%02d%02d%02d_%02d%02d%02d%s_badge_%06u.opus", year % 100, month, day, hour, minute, second,
                     kind == CARD_TIME_AFTER ? "~" : "", (unsigned)number);
    } else {
        n = snprintf(out, room, "badge_%06u.opus", (unsigned)number);
    }
    return (n > 0 && (size_t)n < room) ? (size_t)n : 0;
}

int card_name_time(const char *name, uint16_t *date, uint16_t *time)
{
    int v[6], after = 0;
    if (name_prefix(name, v, &after) == 0 || card_file_number(name) < 0) {
        return CARD_TIME_NONE;
    }
    // a name somebody typed by hand may say anything: only a date and a time of day count
    if (v[1] < 1 || v[1] > 12 || v[2] < 1 || v[2] > 31 || v[3] > 23 || v[4] > 59 || v[5] > 59) {
        return CARD_TIME_NONE;
    }
    *date = (uint16_t)(((2000 + v[0] - 1980) << 9) | (v[1] << 5) | v[2]);
    *time = (uint16_t)((v[3] << 11) | (v[4] << 5) | (v[5] / 2));
    return (after ? CARD_TIME_AFTER : CARD_TIME_START) | ((v[5] & 1) ? CARD_TIME_ODD : 0);
}

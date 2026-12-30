// SPDX-License-Identifier: Apache-2.0
#include "record_names.h"
#include <stdio.h>
#include <string.h>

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
    const int width = (kind & CARD_NUMBER_9) ? 9 : 6;
    kind &= ~CARD_NUMBER_9;
    if (kind == CARD_TIME_START || kind == CARD_TIME_AFTER) {
        n = snprintf(out, room, "%02d%02d%02d_%02d%02d%02d%s_badge_%0*u.opus", year % 100, month, day, hour, minute, second,
                     kind == CARD_TIME_AFTER ? "~" : "", width, (unsigned)number);
    } else {
        n = snprintf(out, room, "badge_%0*u.opus", width, (unsigned)number);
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
    static const int days[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
    // Two-digit years span 2000 through 2099. 2000 is a leap year.
    if (v[1] < 1 || v[1] > 12 || v[2] < 1 || v[2] > days[v[1]] + (v[1] == 2 && v[0] % 4 == 0) ||
        v[3] > 23 || v[4] > 59 || v[5] > 59) {
        return CARD_TIME_NONE;
    }
    *date = (uint16_t)(((2000 + v[0] - 1980) << 9) | (v[1] << 5) | v[2]);
    *time = (uint16_t)((v[3] << 11) | (v[4] << 5) | (v[5] / 2));
    return (after ? CARD_TIME_AFTER : CARD_TIME_START) | ((v[5] & 1) ? CARD_TIME_ODD : 0);
}

int card_number_width(const char *name) {
    if (!name) return 0;
    long number = card_file_number(name);
    if (number < 1) return 0;
    uint16_t date = 0, time = 0;
    int kind = card_name_time(name, &date, &time);
    const char *leaf = kind ? name + ((kind & CARD_TIME_AFTER) ? 15 : 14) : name;
    if (strncmp(leaf, "badge_", 6)) return 0;
    const char *digits = leaf + 6;
    const char *tail = strchr(digits, '.');
    if (!tail || strcmp(tail, ".opus")) return 0;
    size_t width = (size_t)(tail - digits);
    if (width == 9 && number < 100000000) return 9;
    if (width < 6 || (width > 6 && *digits == '0')) return 0;
    return 6;
}

int card_month_valid(const char *month) {
    if (!month || strlen(month)!=7 || strcmp(month+4,"00_")) return 0;
    if (!strcmp(month,"000000_")) return 1;
    for (int i=0;i<4;i++) if (month[i]<'0'||month[i]>'9') return 0;
    int m=(month[2]-'0')*10+month[3]-'0';
    return m>=1 && m<=12;
}

int card_month(const char *name, char month[8]) {
    if (!name || !month || strlen(name)>=CARD_NAME_ROOM || card_file_number(name)<1) return 0;
    uint16_t d=0,t=0;
    strcpy(month,"000000_");
    if ((card_name_time(name,&d,&t)&~CARD_TIME_ODD)==CARD_TIME_START) {
        memcpy(month,name,4);
    }
    return 1;
}

int card_relative(const char *name, char out[CARD_REL_ROOM]) {
    char month[8];
    if (!out || !card_number_width(name) || !card_month(name,month)) return 0;
    int n=snprintf(out,CARD_REL_ROOM,CARD_RECORDINGS "/%s/%s",month,name);
    return n>0 && n<CARD_REL_ROOM;
}

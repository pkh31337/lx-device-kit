// SPDX-License-Identifier: Apache-2.0
// Optional on-card name convention. Names are never identities on the wire.
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define CARD_NAME_ROOM    40     // "261129_142530~_badge_" + nine digits + ".opus" + end

// Directory names sort by local start month. Unknown or estimated dates
// never acquire a precise month just because the card has a FAT timestamp.
#define CARD_RECORDINGS "Recordings"
#define CARD_PREFIX_ROOM 19  // "Recordings/261200_/"
#define CARD_REL_ROOM (CARD_NAME_ROOM + CARD_PREFIX_ROOM)
int card_month(const char *name, char month[8]);
int card_month_valid(const char *month);
int card_relative(const char *name, char out[CARD_REL_ROOM]);

// What the time of a list entry (second form) is.
enum {
    CARD_TIME_NONE = 0,          // not known
    CARD_TIME_START = 1,         // when the recording began, from its name: the wall clock a phone told
    CARD_TIME_AFTER = 2,         // from its name, but "not before": the device had lost its clock with
                                 // the power and went on from the last time it had kept
    CARD_TIME_WRITTEN = 3,       // when the file was last written, from the file system
};
// Added to CARD_TIME_START / CARD_TIME_AFTER: the second in the name is odd. The packed time
// counts seconds in twos; with this the name on the card can be told to the second.
#define CARD_TIME_ODD     0x80
// Negotiated selector flag for a nine-digit, zero-padded file number.
#define CARD_NUMBER_9     0x40

// 6 (normal), 9 (extra zeroes), or 0 if the name cannot round-trip.
int card_number_width(const char *name);

// "badge_000123.opus" -> 123, and the same with the time in front
// ("261129_142530_badge_000123.opus", "261129_142530~_badge_000123.opus"). -1 for any other name.
long card_file_number(const char *name);

// The name for a new recording. [kind] CARD_TIME_NONE: "badge_000123.opus". CARD_TIME_START:
// "261129_142530_badge_000123.opus" (yyMMdd_HHmmss, when it begins). CARD_TIME_AFTER: the same
// with "~" after the time. Returns the length, 0 when [room] is too small.
size_t card_make_name(char *out, size_t room, uint32_t number, int kind,
                      int year, int month, int day, int hour, int minute, int second);

// The time in a name, packed the way the file system packs dates and times. Returns
// CARD_TIME_START or CARD_TIME_AFTER (with CARD_TIME_ODD when the second is odd), or
// CARD_TIME_NONE when the name carries no (sound) time.
int card_name_time(const char *name, uint16_t *date, uint16_t *time);
#ifdef __cplusplus
}
#endif

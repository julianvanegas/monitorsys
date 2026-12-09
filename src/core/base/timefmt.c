#include "core/base/timefmt.h"

#include <stdio.h>

#define SECONDS_PER_DAY 86400

typedef struct {
    int64_t year;
    unsigned month;
    unsigned day;
} civil_date;

/* Días desde 1970-01-01 a fecha gregoriana proléptica (algoritmo de H. Hinnant). */
static civil_date civil_from_days(int64_t days) {
    days += 719468;
    const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    const unsigned doe = (unsigned)(days - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    civil_date date;
    date.day = doy - (153 * mp + 2) / 5 + 1;
    date.month = mp < 10 ? mp + 3 : mp - 9;
    date.year = (int64_t)yoe + era * 400 + (date.month <= 2 ? 1 : 0);
    return date;
}

typedef struct {
    civil_date date;
    int64_t days; /* desde 1970-01-01 */
    int64_t secs; /* del día, 0..86399 */
} split_time;

static split_time split(int64_t epoch_s) {
    split_time t;
    t.days = epoch_s / SECONDS_PER_DAY;
    t.secs = epoch_s % SECONDS_PER_DAY;
    if (t.secs < 0) {
        t.secs += SECONDS_PER_DAY;
        t.days--;
    }
    t.date = civil_from_days(t.days);
    return t;
}

void ms_format_utc(int64_t epoch_s, char *buf, size_t size) {
    split_time t = split(epoch_s);
    snprintf(buf, size, "%04lld-%02u-%02uT%02lld:%02lld:%02lldZ", (long long)t.date.year,
             t.date.month, t.date.day, (long long)(t.secs / 3600),
             (long long)(t.secs % 3600 / 60), (long long)(t.secs % 60));
}

void ms_format_rfc5322(int64_t epoch_s, char *buf, size_t size) {
    static const char *const DAYS[] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};
    static const char *const MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                         "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    split_time t = split(epoch_s);
    int64_t weekday = t.days % 7; /* 1970-01-01 fue jueves */
    if (weekday < 0) {
        weekday += 7;
    }
    snprintf(buf, size, "%s, %02u %s %04lld %02lld:%02lld:%02lld +0000", DAYS[weekday],
             t.date.day, MONTHS[t.date.month - 1], (long long)t.date.year,
             (long long)(t.secs / 3600), (long long)(t.secs % 3600 / 60), (long long)(t.secs % 60));
}

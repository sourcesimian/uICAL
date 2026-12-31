/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/datecalc.h"

namespace uICAL {
    // Returns signed number of days since civil 1970-01-01.
    // Negative values represent dates prior to 1970-01-01.
    // Source: Howard Hinnant's civil calendar algorithms.
    int64_t days_from_civil(int y, unsigned m, unsigned d) noexcept {
        y -= (m <= 2) ? 1 : 0;
        const int64_t era = (y >= 0 ? y : y - 399) / 400;
        const unsigned yoe = static_cast<unsigned>(y - era * 400);            // [0, 399]
        const unsigned doy = (153u * (m + (m > 2 ? static_cast<unsigned>(-3) : 9u)) + 2u) / 5u + d - 1u;
        const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;        // [0, 146096]
        return era * 146097LL + static_cast<int64_t>(doe) - 719468LL;
    }

    // Returns (year, month, day) in proleptic Gregorian calendar for signed days since 1970-01-01.
    std::tuple<int, unsigned, unsigned> civil_from_days(int64_t z) noexcept {
        z += 719468LL;
        const int64_t era = (z >= 0 ? z : z - 146096LL) / 146097LL;
        const unsigned doe = static_cast<unsigned>(z - era * 146097LL);
        const unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
        const int64_t y = static_cast<int64_t>(yoe) + era * 400LL;
        const unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
        const unsigned mp = (5u * doy + 2u) / 153u;
        const unsigned d = doy - (153u * mp + 2u) / 5u + 1u;
        const unsigned m = mp + (mp < 10u ? 3u : static_cast<unsigned>(-9));
        return std::tuple<int, unsigned, unsigned>(static_cast<int>(y + (m <= 2u ? 1 : 0)), m, d);
    }

    bool is_leap(int y) noexcept {
        return (y % 4 == 0) && (y % 100 != 0 || y % 400 == 0);
    }

    unsigned last_day_of_month_common_year(unsigned m) noexcept {
        if (m < 1 || m > 12) return 0;
        constexpr unsigned char a[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        return a[m - 1];
    }

    unsigned last_day_of_month(int y, unsigned m) noexcept {
        if (m < 1 || m > 12) return 0;
        return (m != 2 || !is_leap(y)) ? last_day_of_month_common_year(m) : 29u;
    }

    // Returns day of week in civil calendar [0, 6] -> [Sun, Sat]
    unsigned weekday_from_days(int64_t z) noexcept {
        int64_t r = (z + 4LL) % 7LL;
        if (r < 0) r += 7LL;
        return static_cast<unsigned>(r);
    }

    // Euclidean floor division into (signed days, 0..23 hours, 0..59 mins, 0..59 secs)
    dhms_t to_dhms(seconds_t seconds) noexcept {
        int64_t days = seconds / 86400LL;
        int64_t rem = seconds % 86400LL;
        if (rem < 0) {
            rem += 86400LL;
            days -= 1LL;
        }
        unsigned hour = static_cast<unsigned>(rem / 3600LL);
        rem %= 3600LL;
        unsigned minute = static_cast<unsigned>(rem / 60LL);
        unsigned second = static_cast<unsigned>(rem % 60LL);
        return dhms_t(days, hour, minute, second);
    }

    seconds_t to_seconds(int64_t day, unsigned hour, unsigned minute, unsigned second) noexcept {
        return day * 86400LL + static_cast<int64_t>(hour) * 3600LL +
               static_cast<int64_t>(minute) * 60LL + static_cast<int64_t>(second);
    }
}

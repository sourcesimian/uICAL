/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_datecalc_h
#define uical_datecalc_h

#include <cstdint>
#include <tuple>
#include "uICAL/types.h"

namespace uICAL {
    int64_t days_from_civil(int y, unsigned m, unsigned d) noexcept;
    std::tuple<int, unsigned, unsigned> civil_from_days(int64_t z) noexcept;
    bool is_leap(int y) noexcept;
    unsigned last_day_of_month_common_year(unsigned m) noexcept;
    unsigned last_day_of_month(int y, unsigned m) noexcept;
    unsigned weekday_from_days(int64_t z) noexcept;

    using dhms_t = std::tuple<int64_t, unsigned, unsigned, unsigned>;

    dhms_t to_dhms(seconds_t seconds) noexcept;
    seconds_t to_seconds(int64_t day, unsigned hour, unsigned minute, unsigned second) noexcept;
}
#endif

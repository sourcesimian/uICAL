/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/datecalc.h"
#include "uICAL/epochtime.h"
#include "uICAL/tz.h"

namespace uICAL {
    constexpr seconds_t EpochTime::NaN;

    EpochTime::EpochTime()
    : epochSeconds(NaN)
    {}

    EpochTime::EpochTime(int year, unsigned month, unsigned day,
                         unsigned hour, unsigned minute, unsigned second,
                         const TZ_ptr& tz) {
        int64_t epochDays = days_from_civil(year, month, day);
        seconds_t localSec = to_seconds(epochDays, hour, minute, second);
        this->epochSeconds = tz ? tz->toUTC(localSec) : localSec;
    }

    EpochTime::EpochTime(seconds_t seconds)
    : epochSeconds(seconds)
    {}

    bool EpochTime::valid() const {
        return this->epochSeconds != NaN;
    }

    EpochTime::ymd_t EpochTime::ymd(const TZ_ptr& tz) const {
        seconds_t localSec = tz ? tz->fromUTC(this->epochSeconds) : this->epochSeconds;
        auto dhms = to_dhms(localSec);
        return civil_from_days(std::get<0>(dhms));
    }

    EpochTime::ymdhms_t EpochTime::ymdhms(const TZ_ptr& tz) const {
        seconds_t localSec = tz ? tz->fromUTC(this->epochSeconds) : this->epochSeconds;
        auto dhms = to_dhms(localSec);
        auto ymdVal = civil_from_days(std::get<0>(dhms));
        return ymdhms_t(
            std::get<0>(ymdVal), std::get<1>(ymdVal), std::get<2>(ymdVal),
            std::get<1>(dhms), std::get<2>(dhms), std::get<3>(dhms)
        );
    }

    seconds_t EpochTime::operator - (const EpochTime& other) const {
        return this->epochSeconds - other.epochSeconds;
    }

    bool EpochTime::operator > (const EpochTime& other) const {
        return this->epochSeconds > other.epochSeconds;
    }

    bool EpochTime::operator < (const EpochTime& other) const {
        return this->epochSeconds < other.epochSeconds;
    }

    bool EpochTime::operator <= (const EpochTime& other) const {
        return this->epochSeconds <= other.epochSeconds;
    }

    bool EpochTime::operator >= (const EpochTime& other) const {
        return this->epochSeconds >= other.epochSeconds;
    }

    bool EpochTime::operator == (const EpochTime& other) const {
        return this->epochSeconds == other.epochSeconds;
    }

    bool EpochTime::operator != (const EpochTime& other) const {
        return this->epochSeconds != other.epochSeconds;
    }

    void EpochTime::str(ostream& out) const {
        out << static_cast<long long int>(this->epochSeconds);
    }
}

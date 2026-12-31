/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_epochtime_h
#define uical_epochtime_h

#include <limits>
#include <tuple>
#include "uICAL/base.h"
#include "uICAL/types.h"

namespace uICAL {
    class TZ;

    class EpochTime : public Base {
        public:
            EpochTime();
            EpochTime(int year, unsigned month, unsigned day,
                      unsigned hour, unsigned minute, unsigned second,
                      const TZ_ptr& tz);
            explicit EpochTime(seconds_t seconds);

            using ymd_t = std::tuple<int, unsigned, unsigned>;
            using ymdhms_t = std::tuple<int, unsigned, unsigned, unsigned, unsigned, unsigned>;

            bool valid() const;

            ymd_t ymd(const TZ_ptr& tz) const;
            ymdhms_t ymdhms(const TZ_ptr& tz) const;

            seconds_t operator - (const EpochTime& other) const;

            bool operator > (const EpochTime& other) const;
            bool operator < (const EpochTime& other) const;
            bool operator <= (const EpochTime& other) const;
            bool operator >= (const EpochTime& other) const;
            bool operator == (const EpochTime& other) const;
            bool operator != (const EpochTime& other) const;

            void str(ostream& out) const override;

            seconds_t epochSeconds;

        protected:
            static constexpr seconds_t NaN = std::numeric_limits<seconds_t>::min();
    };
}
#endif

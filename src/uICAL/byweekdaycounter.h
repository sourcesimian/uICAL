/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_byweekdaycounter_h
#define uical_byweekdaycounter_h

#include <vector>
#include "uICAL/counter.h"
#include "uICAL/rrule.h"

namespace uICAL {
    class ByWeekDayCounter : public CounterT<RRule::Day_pair> {
        public:
            static Counter_ptr init(const values_t& values, const RRule_ptr& r);
            static Counter_ptr init(value_t value, const RRule_ptr& r);

            ByWeekDayCounter(const values_t& values, const RRule_ptr& r);
            virtual ~ByWeekDayCounter() = default;

            bool reset(const DateStamp& start) override;
            DateStamp value() const override;
            bool next() override;
            bool syncLock(const DateStamp& from, const DateStamp& now) const override;

        protected:
            const string name() const override { return "ByWeekDay"; }
            void wrap() override;

            // Copied by value from RRule to avoid dangling reference to RRule_ptr
            RRule::Freq freq;
            DateTime::Day wkst;
            bool hasByWeekNo;
            bool hasByMonth;

            RRule::Day_vector byIndexedDay;
            std::vector<DateTime::Day> byDayOfWeek;

            std::vector<unsigned> resolvedOffsets;
            size_t resolvedIdx;
    };
}
#endif

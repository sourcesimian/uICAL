/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_veventiter_h
#define uical_veventiter_h

#include <cstdint>
#include <functional>
#include "uICAL/types.h"
#include "uICAL/datetime.h"
#include "uICAL/dateperiod.h"

namespace uICAL {
    class VEvent;
    class RRuleIter;

    class VEventIter {
        public:
            VEventIter(const VEvent_ptr& ice,
                       const DateTime& begin,
                       const DateTime& end,
                       uint32_t maxIterations = 10000,
                       std::function<void()> yieldCallback = nullptr);

            bool next();
            DateTime now() const;
            CalendarEntry_ptr entry() const;
            CalendarEntry entryValue() const;

        private:
            bool isExcluded(const DateTime& dt) const;
            bool inWindow(const DateTime& occStart) const;
            void advanceRRule();
            void advanceRDate();

            const VEvent_ptr ice;
            RRuleIter_ptr rrule;
            DateTime range_begin;
            DateTime range_end;
            DatePeriod span;

            bool singleMode;
            bool singleConsumed;

            bool hasRRuleVal;
            DateTime rruleVal;

            size_t rdateIdx;
            bool hasRDateVal;
            DateTime rdateVal;

            DateTime currentVal;
            bool hasCurrent;
    };

    // Explicit comparators for VEventIter_ptr (avoids overloading std::shared_ptr operators)
    struct VEventIterPtrLess {
        bool operator()(const VEventIter_ptr& a, const VEventIter_ptr& b) const {
            return a->now() < b->now();
        }
    };

    struct VEventIterPtrGreater {
        bool operator()(const VEventIter_ptr& a, const VEventIter_ptr& b) const {
            return a->now() > b->now();
        }
    };
}
#endif

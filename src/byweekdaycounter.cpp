/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/util.h"
#include "uICAL/rrule.h"
#include "uICAL/byweekdaycounter.h"

namespace uICAL {
    Counter_ptr ByWeekDayCounter::init(const values_t& values, const RRule_ptr& p) {
        return std::make_shared<ByWeekDayCounter>(values, p);
    }

    Counter_ptr ByWeekDayCounter::init(value_t value, const RRule_ptr& p) {
        return std::make_shared<ByWeekDayCounter>(values_t{value}, p);
    }

    ByWeekDayCounter::ByWeekDayCounter(const values_t& values, const RRule_ptr& r)
    : CounterT(values)
    , freq(r ? r->freq : RRule::Freq::WEEKLY)
    , wkst(r ? r->wkst : DateTime::Day::MON)
    , hasByWeekNo(r && !r->byWeekNo.empty())
    , hasByMonth(r && !r->byMonth.empty())
    , resolvedIdx(0)
    {
        for (const RRule::Day_pair& id : values) {
            if (id.first != 0) {
                this->byIndexedDay.push_back(id);
            } else {
                this->byDayOfWeek.push_back(id.second);
            }
        }
    }

    bool ByWeekDayCounter::syncLock(const DateStamp& from, const DateStamp& now) const {
        return from <= now;
    }

    void ByWeekDayCounter::wrap() {
        this->resolvedIdx = 0;
    }

    bool ByWeekDayCounter::reset(const DateStamp& base) {
        this->base = base;
        this->resolvedOffsets.clear();
        this->resolvedIdx = 0;

        unsigned span = 7;
        if (this->hasByWeekNo) {
            span = 7;
            this->base.decDay(DateTime::daysUntil(this->wkst, this->base.dayOfWeek()));
        } else if (this->hasByMonth) {
            span = this->base.daysInMonth();
            this->base.day = 1;
        } else if (this->freq == RRule::Freq::DAILY || this->freq == RRule::Freq::MONTHLY) {
            span = this->base.daysInMonth();
            this->base.day = 1;
        } else if (this->freq == RRule::Freq::YEARLY) {
            span = this->base.daysInYear();
            this->base.month = 1;
            this->base.day = 1;
        } else if (this->freq == RRule::Freq::WEEKLY) {
            span = 7;
            this->base.decDay(DateTime::daysUntil(this->wkst, this->base.dayOfWeek()));
        } else {
            // SECONDLY / MINUTELY / HOURLY: limit within current day/month
            span = this->base.daysInMonth();
            this->base.day = 1;
        }

        DateTime::Day firstDayOfSpan = this->base.dayOfWeek();

        // Expand unindexed weekdays (e.g., MO, WE, FR) across [0, span)
        for (DateTime::Day dow : this->byDayOfWeek) {
            unsigned offset = DateTime::daysUntil(firstDayOfSpan, dow);
            while (offset < span) {
                this->resolvedOffsets.push_back(offset);
                offset += 7u;
            }
        }

        // Expand indexed weekdays (e.g., 1MO, -1SU, 5MO) strictly within [0, span)
        for (const RRule::Day_pair& id : this->byIndexedDay) {
            int offset = DateTime::daysUntil(firstDayOfSpan, id.first, id.second, span);
            if (offset >= 0 && static_cast<unsigned>(offset) < span) {
                this->resolvedOffsets.push_back(static_cast<unsigned>(offset));
            }
        }

        if (this->resolvedOffsets.empty()) {
            return false;
        }

        std::sort(this->resolvedOffsets.begin(), this->resolvedOffsets.end());
        this->resolvedOffsets.erase(
            std::unique(this->resolvedOffsets.begin(), this->resolvedOffsets.end()),
            this->resolvedOffsets.end());
        return true;
    }

    bool ByWeekDayCounter::next() {
        ++this->resolvedIdx;
        if (this->resolvedIdx >= this->resolvedOffsets.size()) {
            this->resolvedIdx = 0;
            return false;
        }
        return true;
    }

    DateStamp ByWeekDayCounter::value() const {
        if (this->resolvedIdx >= this->resolvedOffsets.size()) {
            #if UICAL_EXCEPTIONS_ENABLED
                throw RecurrenceError("No value available");
            #else
                return DateStamp();
            #endif
        }
        DateStamp ds = this->base;
        ds.incDay(this->resolvedOffsets[this->resolvedIdx]);
        return ds;
    }
}

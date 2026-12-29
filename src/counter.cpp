/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/util.h"
#include "uICAL/logging.h"
#include "uICAL/datecalc.h"
#include "uICAL/counter.h"

namespace uICAL {

    bool Counter::reset(const DateStamp& base) {
        this->wrap();
        this->base = base;
        return true;
    }

    void Counter::str(ostream& out) const {
        out << "<" << this->name() << ">";
    }

    // -------------------------------------------------------------------------
    // BySecondCounter
    // -------------------------------------------------------------------------
    Counter_ptr BySecondCounter::init(const values_t& values) {
        return std::make_shared<BySecondCounter>(values);
    }

    Counter_ptr BySecondCounter::init(value_t value) {
        return std::make_shared<BySecondCounter>(values_t{value});
    }

    DateStamp BySecondCounter::value() const {
        DateStamp now = this->base;
        now.second = *this->it;
        return now;
    }

    bool BySecondCounter::syncLock(const DateStamp& from, const DateStamp& now) const {
        return from.second <= now.second;
    }

    const string BySecondCounter::name() const { return "BySecond"; }

    // -------------------------------------------------------------------------
    // ByMinuteCounter
    // -------------------------------------------------------------------------
    Counter_ptr ByMinuteCounter::init(const values_t& values) {
        return std::make_shared<ByMinuteCounter>(values);
    }

    Counter_ptr ByMinuteCounter::init(value_t value) {
        return std::make_shared<ByMinuteCounter>(values_t{value});
    }

    bool ByMinuteCounter::reset(const DateStamp& base) {
        DateStamp b = base;
        b.second = 0;
        return CounterT::reset(b);
    }

    DateStamp ByMinuteCounter::value() const {
        DateStamp now = this->base;
        now.minute = *this->it;
        return now;
    }

    bool ByMinuteCounter::syncLock(const DateStamp& from, const DateStamp& now) const {
        return from.minute <= now.minute;
    }

    const string ByMinuteCounter::name() const { return "ByMinute"; }

    // -------------------------------------------------------------------------
    // ByHourCounter
    // -------------------------------------------------------------------------
    Counter_ptr ByHourCounter::init(const values_t& values) {
        return std::make_shared<ByHourCounter>(values);
    }

    Counter_ptr ByHourCounter::init(value_t value) {
        return std::make_shared<ByHourCounter>(values_t{value});
    }

    bool ByHourCounter::reset(const DateStamp& base) {
        DateStamp b = base;
        b.second = 0;
        b.minute = 0;
        return CounterT::reset(b);
    }

    DateStamp ByHourCounter::value() const {
        DateStamp now = this->base;
        now.hour = *this->it;
        return now;
    }

    bool ByHourCounter::syncLock(const DateStamp& from, const DateStamp& now) const {
        return from.hour <= now.hour;
    }

    const string ByHourCounter::name() const { return "ByHour"; }

    // -------------------------------------------------------------------------
    // ByMonthDayCounter (resolves negative/positive days & sorts chronologically)
    // -------------------------------------------------------------------------
    Counter_ptr ByMonthDayCounter::init(const values_t& values, InvalidDateMode mode) {
        return std::make_shared<ByMonthDayCounter>(values, mode);
    }

    Counter_ptr ByMonthDayCounter::init(value_t value, InvalidDateMode mode) {
        return std::make_shared<ByMonthDayCounter>(values_t{value}, mode);
    }

    bool ByMonthDayCounter::reset(const DateStamp& base) {
        this->base = base;
        this->resolvedDays.clear();
        this->resolvedIdx = 0;

        int daysInMonth = static_cast<int>(this->base.daysInMonth());
        if (daysInMonth <= 0) return false;

        for (int v : this->values) {
            if (v > 0) {
                if (v <= daysInMonth) {
                    this->resolvedDays.push_back(static_cast<unsigned>(v));
                } else if (this->mode == InvalidDateMode::BACKWARD) {
                    this->resolvedDays.push_back(static_cast<unsigned>(daysInMonth));
                }
            } else if (v < 0) {
                int resolved = daysInMonth + v + 1;
                if (resolved >= 1) {
                    this->resolvedDays.push_back(static_cast<unsigned>(resolved));
                } else if (this->mode == InvalidDateMode::BACKWARD) {
                    this->resolvedDays.push_back(1u);
                }
            }
        }

        if (this->resolvedDays.empty()) {
            return false;
        }
        std::sort(this->resolvedDays.begin(), this->resolvedDays.end());
        this->resolvedDays.erase(
            std::unique(this->resolvedDays.begin(), this->resolvedDays.end()),
            this->resolvedDays.end());
        return true;
    }

    DateStamp ByMonthDayCounter::value() const {
        DateStamp now = this->base;
        if (this->resolvedIdx < this->resolvedDays.size()) {
            now.day = this->resolvedDays[this->resolvedIdx];
        }
        return now;
    }

    bool ByMonthDayCounter::next() {
        ++this->resolvedIdx;
        if (this->resolvedIdx >= this->resolvedDays.size()) {
            this->resolvedIdx = 0;
            return false;
        }
        return true;
    }

    bool ByMonthDayCounter::syncLock(const DateStamp& from, const DateStamp& now) const {
        return from.day <= now.day;
    }

    const string ByMonthDayCounter::name() const { return "ByMonthDay"; }

    // -------------------------------------------------------------------------
    // ByWeekNoCounter
    // -------------------------------------------------------------------------
    Counter_ptr ByWeekNoCounter::init(const values_t& values, DateTime::Day wkst) {
        return std::make_shared<ByWeekNoCounter>(values, wkst);
    }

    Counter_ptr ByWeekNoCounter::init(value_t value, DateTime::Day wkst) {
        return std::make_shared<ByWeekNoCounter>(values_t{value}, wkst);
    }

    DateStamp ByWeekNoCounter::value() const {
        DateStamp now = this->base;
        now.setWeekNo(*this->it, this->wkst);
        return now;
    }

    bool ByWeekNoCounter::syncLock(const DateStamp& from, const DateStamp& now) const {
        return from.weekNo(this->wkst) <= now.weekNo(this->wkst);
    }

    const string ByWeekNoCounter::name() const { return "ByWeekNo"; }

    // -------------------------------------------------------------------------
    // ByMonthCounter
    // -------------------------------------------------------------------------
    Counter_ptr ByMonthCounter::init(const values_t& values) {
        return std::make_shared<ByMonthCounter>(values);
    }

    Counter_ptr ByMonthCounter::init(value_t value) {
        return std::make_shared<ByMonthCounter>(values_t{value});
    }

    bool ByMonthCounter::reset(const DateStamp& base) {
        DateStamp b = base;
        b.day = 1;
        return CounterT::reset(b);
    }

    DateStamp ByMonthCounter::value() const {
        DateStamp now = this->base;
        now.month = *this->it;
        return now;
    }

    bool ByMonthCounter::syncLock(const DateStamp& from, const DateStamp& now) const {
        return from.month <= now.month;
    }

    const string ByMonthCounter::name() const { return "ByMonth"; }

    // -------------------------------------------------------------------------
    // ByYearDayCounter (fixed negative offset: daysInYear + v, not +1)
    // -------------------------------------------------------------------------
    Counter_ptr ByYearDayCounter::init(const values_t& values, InvalidDateMode mode) {
        return std::make_shared<ByYearDayCounter>(values, mode);
    }

    Counter_ptr ByYearDayCounter::init(value_t value, InvalidDateMode mode) {
        return std::make_shared<ByYearDayCounter>(values_t{value}, mode);
    }

    bool ByYearDayCounter::reset(const DateStamp& base) {
        DateStamp b = base;
        b.month = 1;
        b.day = 1;
        this->base = b;
        this->resolvedOffsets.clear();
        this->resolvedIdx = 0;

        int daysInYear = static_cast<int>(this->base.daysInYear());
        for (int v : this->values) {
            if (v > 0) {
                if (v <= daysInYear) {
                    this->resolvedOffsets.push_back(static_cast<unsigned>(v - 1));
                } else if (this->mode == InvalidDateMode::BACKWARD) {
                    this->resolvedOffsets.push_back(static_cast<unsigned>(daysInYear - 1));
                }
            } else if (v < 0) {
                // -1 => last day of year => offset (daysInYear - 1) from Jan 1
                int offset = daysInYear + v;
                if (offset >= 0) {
                    this->resolvedOffsets.push_back(static_cast<unsigned>(offset));
                } else if (this->mode == InvalidDateMode::BACKWARD) {
                    this->resolvedOffsets.push_back(0u);
                }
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

    DateStamp ByYearDayCounter::value() const {
        DateStamp now = this->base;
        if (this->resolvedIdx < this->resolvedOffsets.size()) {
            now.incDay(this->resolvedOffsets[this->resolvedIdx]);
        }
        return now;
    }

    bool ByYearDayCounter::next() {
        ++this->resolvedIdx;
        if (this->resolvedIdx >= this->resolvedOffsets.size()) {
            this->resolvedIdx = 0;
            return false;
        }
        return true;
    }

    bool ByYearDayCounter::syncLock(const DateStamp& from, const DateStamp& now) const {
        return from.dayOfYear() <= now.dayOfYear();
    }

    const string ByYearDayCounter::name() const { return "ByYearDay"; }

    // -------------------------------------------------------------------------
    // IncCounter subclasses (with O(1) advanceTo)
    // -------------------------------------------------------------------------
    void IncCounter::str(ostream& out) const {
        out << "<" << this->name() << " " << this->interval << ">";
    }

    Counter_ptr SecondInc::init(unsigned interval) {
        return std::make_shared<SecondInc>(interval);
    }

    bool SecondInc::reset(const DateStamp& base) {
        return IncCounter::reset(base);
    }

    bool SecondInc::next() {
        unsigned minute = this->base.minute;
        this->base.incSecond(this->interval);
        return minute == this->base.minute;
    }

    void SecondInc::advanceTo(const DateStamp& target) {
        if (target <= this->base) return;
        seconds_t sBase = to_seconds(days_from_civil(this->base.year, this->base.month, this->base.day),
                                     this->base.hour, this->base.minute, this->base.second);
        seconds_t sTarget = to_seconds(days_from_civil(target.year, target.month, target.day),
                                       target.hour, target.minute, target.second);
        int64_t steps = (sTarget - sBase) / static_cast<int64_t>(this->interval);
        if (steps > 0) {
            seconds_t newSec = sBase + steps * static_cast<int64_t>(this->interval);
            auto dhms = to_dhms(newSec);
            auto ymd = civil_from_days(std::get<0>(dhms));
            this->base = DateStamp(std::get<0>(ymd), std::get<1>(ymd), std::get<2>(ymd),
                                   std::get<1>(dhms), std::get<2>(dhms), std::get<3>(dhms));
        }
    }

    const string SecondInc::name() const { return "SecondInc"; }

    Counter_ptr MinuteInc::init(unsigned interval) {
        return std::make_shared<MinuteInc>(interval);
    }

    bool MinuteInc::reset(const DateStamp& base) {
        DateStamp b = base;
        b.second = 0;
        return IncCounter::reset(b);
    }

    bool MinuteInc::next() {
        unsigned hour = this->base.hour;
        this->base.incMinute(this->interval);
        return hour == this->base.hour;
    }

    void MinuteInc::advanceTo(const DateStamp& target) {
        if (target <= this->base) return;
        seconds_t sBase = to_seconds(days_from_civil(this->base.year, this->base.month, this->base.day),
                                     this->base.hour, this->base.minute, this->base.second);
        seconds_t sTarget = to_seconds(days_from_civil(target.year, target.month, target.day),
                                       target.hour, target.minute, target.second);
        int64_t stepSec = static_cast<int64_t>(this->interval) * 60LL;
        int64_t steps = (sTarget - sBase) / stepSec;
        if (steps > 0) {
            seconds_t newSec = sBase + steps * stepSec;
            auto dhms = to_dhms(newSec);
            auto ymd = civil_from_days(std::get<0>(dhms));
            this->base = DateStamp(std::get<0>(ymd), std::get<1>(ymd), std::get<2>(ymd),
                                   std::get<1>(dhms), std::get<2>(dhms), std::get<3>(dhms));
        }
    }

    const string MinuteInc::name() const { return "MinuteInc"; }

    Counter_ptr HourInc::init(unsigned interval) {
        return std::make_shared<HourInc>(interval);
    }

    bool HourInc::reset(const DateStamp& base) {
        DateStamp b = base;
        b.second = 0;
        b.minute = 0;
        return IncCounter::reset(b);
    }

    bool HourInc::next() {
        unsigned day = this->base.day;
        this->base.incHour(this->interval);
        return day == this->base.day;
    }

    void HourInc::advanceTo(const DateStamp& target) {
        if (target <= this->base) return;
        seconds_t sBase = to_seconds(days_from_civil(this->base.year, this->base.month, this->base.day),
                                     this->base.hour, this->base.minute, this->base.second);
        seconds_t sTarget = to_seconds(days_from_civil(target.year, target.month, target.day),
                                       target.hour, target.minute, target.second);
        int64_t stepSec = static_cast<int64_t>(this->interval) * 3600LL;
        int64_t steps = (sTarget - sBase) / stepSec;
        if (steps > 0) {
            seconds_t newSec = sBase + steps * stepSec;
            auto dhms = to_dhms(newSec);
            auto ymd = civil_from_days(std::get<0>(dhms));
            this->base = DateStamp(std::get<0>(ymd), std::get<1>(ymd), std::get<2>(ymd),
                                   std::get<1>(dhms), std::get<2>(dhms), std::get<3>(dhms));
        }
    }

    const string HourInc::name() const { return "HourInc"; }

    Counter_ptr DayInc::init(unsigned interval) {
        return std::make_shared<DayInc>(interval);
    }

    bool DayInc::next() {
        unsigned month = this->base.month;
        this->base.incDay(this->interval);
        return month == this->base.month;
    }

    void DayInc::advanceTo(const DateStamp& target) {
        if (target <= this->base) return;
        int64_t dBase = days_from_civil(this->base.year, this->base.month, this->base.day);
        int64_t dTarget = days_from_civil(target.year, target.month, target.day);
        if (dTarget > dBase) {
            int64_t steps = (dTarget - dBase) / static_cast<int64_t>(this->interval);
            if (steps > 0) {
                this->base.incDay(static_cast<unsigned>(steps * static_cast<int64_t>(this->interval)));
            }
        }
    }

    const string DayInc::name() const { return "DayInc"; }

    Counter_ptr WeekInc::init(unsigned interval, DateTime::Day wkst) {
        return std::make_shared<WeekInc>(interval, wkst);
    }

    bool WeekInc::reset(const DateStamp& base) {
        DateStamp b = base;
        // Align to start of week according to wkst
        b.decDay(DateTime::daysUntil(this->wkst, b.dayOfWeek()));
        return IncCounter::reset(b);
    }

    bool WeekInc::next() {
        int year = this->base.year;
        this->base.incDay(7u * this->interval);
        return year == this->base.year;
    }

    void WeekInc::advanceTo(const DateStamp& target) {
        if (target <= this->base) return;
        int64_t dBase = days_from_civil(this->base.year, this->base.month, this->base.day);
        int64_t dTarget = days_from_civil(target.year, target.month, target.day);
        int64_t stepDays = 7LL * static_cast<int64_t>(this->interval);
        if (dTarget > dBase) {
            int64_t steps = (dTarget - dBase) / stepDays;
            if (steps > 0) {
                this->base.incDay(static_cast<unsigned>(steps * stepDays));
            }
        }
    }

    const string WeekInc::name() const { return "WeekInc"; }

    Counter_ptr MonthInc::init(unsigned interval) {
        return std::make_shared<MonthInc>(interval);
    }

    bool MonthInc::reset(const DateStamp& base) {
        DateStamp b = base;
        b.day = 1;
        return IncCounter::reset(b);
    }

    bool MonthInc::next() {
        int year = this->base.year;
        this->base.day = 1;
        this->base.incMonth(this->interval);
        return year == this->base.year;
    }

    void MonthInc::advanceTo(const DateStamp& target) {
        if (target <= this->base) return;
        int64_t mBase = static_cast<int64_t>(this->base.year) * 12LL + static_cast<int64_t>(this->base.month - 1u);
        int64_t mTarget = static_cast<int64_t>(target.year) * 12LL + static_cast<int64_t>(target.month - 1u);
        if (mTarget > mBase) {
            int64_t steps = (mTarget - mBase) / static_cast<int64_t>(this->interval);
            if (steps > 0) {
                this->base.incMonth(static_cast<unsigned>(steps * static_cast<int64_t>(this->interval)));
            }
        }
    }

    const string MonthInc::name() const { return "MonthInc"; }

    Counter_ptr YearInc::init(unsigned interval) {
        return std::make_shared<YearInc>(interval);
    }

    bool YearInc::reset(const DateStamp& base) {
        DateStamp b = base;
        b.day = 1;
        b.month = 1;
        return IncCounter::reset(b);
    }

    bool YearInc::next() {
        this->base.day = 1;
        this->base.month = 1;
        this->base.incYear(this->interval);
        return true;
    }

    void YearInc::advanceTo(const DateStamp& target) {
        if (target.year > this->base.year) {
            unsigned diff = static_cast<unsigned>(target.year - this->base.year);
            unsigned steps = diff / this->interval;
            if (steps > 0) {
                this->base.incYear(steps * this->interval);
            }
        }
    }

    const string YearInc::name() const { return "YearInc"; }

}

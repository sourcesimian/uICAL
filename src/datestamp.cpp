/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/datecalc.h"
#include "uICAL/datestamp.h"
#include "uICAL/tz.h"

namespace uICAL {
    namespace {
        bool parseFixedDigits(const char* p, size_t n, int& out) {
            int v = 0;
            for (size_t i = 0; i < n; ++i) {
                if (p[i] < '0' || p[i] > '9') return false;
                v = v * 10 + (p[i] - '0');
            }
            out = v;
            return true;
        }
    }

    DateStamp::DateStamp()
    : year(0)
    , month(0)
    , day(0)
    , hour(0)
    , minute(0)
    , second(0)
    {}

    bool DateStamp::parse(const string& datestamp, DateStamp& out) {
        if (datestamp.length() != 15) {
            return false;
        }
        const char* s = datestamp.c_str();
        if (s[8] != 'T' && s[8] != 't') {
            return false;
        }
        int y = 0, mo = 0, d = 0, h = 0, mi = 0, se = 0;
        if (!parseFixedDigits(s, 4, y) ||
            !parseFixedDigits(s + 4, 2, mo) ||
            !parseFixedDigits(s + 6, 2, d) ||
            !parseFixedDigits(s + 9, 2, h) ||
            !parseFixedDigits(s + 11, 2, mi) ||
            !parseFixedDigits(s + 13, 2, se)) {
            return false;
        }
        if (y < 1 || y > 9999) return false;
        if (mo < 1 || mo > 12) return false;
        unsigned maxDay = last_day_of_month(y, static_cast<unsigned>(mo));
        if (d < 1 || static_cast<unsigned>(d) > maxDay) return false;
        if (h < 0 || h > 23) return false;
        if (mi < 0 || mi > 59) return false;
        if (se < 0 || se > 59) return false;

        out.year = y;
        out.month = static_cast<unsigned>(mo);
        out.day = static_cast<unsigned>(d);
        out.hour = static_cast<unsigned>(h);
        out.minute = static_cast<unsigned>(mi);
        out.second = static_cast<unsigned>(se);
        return true;
    }

    DateStamp::DateStamp(const string& datestamp)
    : DateStamp()
    {
        if (!DateStamp::parse(datestamp, *this)) {
            #if UICAL_EXCEPTIONS_ENABLED
                throw ValueError(string("Bad datestamp: \"") + datestamp + "\"");
            #endif
        }
    }

    DateStamp::DateStamp(int year, unsigned month, unsigned day,
                         unsigned hour, unsigned minute, unsigned second)
    : year(year)
    , month(month)
    , day(day)
    , hour(hour)
    , minute(minute)
    , second(second)
    {
        this->validate();
    }

    void DateStamp::validate() const {
        if (this->valid()) {
            return;
        }
        ostream m;
        m << "Invalid ";
        if (this->year < 1 || this->year > 9999) {
            m << "year: " << this->year;
        } else if (this->month < 1 || this->month > 12) {
            m << "month: " << this->month;
        } else if (this->day < 1 || this->day > last_day_of_month(this->year, this->month)) {
            m << "day: " << this->day;
        } else if (this->hour > 23) {
            m << "hour: " << this->hour;
        } else if (this->minute > 59) {
            m << "minute: " << this->minute;
        } else {
            m << "second: " << this->second;
        }
        #if UICAL_EXCEPTIONS_ENABLED
            throw ValueError(m.str());
        #endif
    }

    bool DateStamp::valid() const {
        if (this->year < 1 || this->year > 9999) return false;
        if (this->month < 1 || this->month > 12) return false;
        if (this->day < 1 || this->day > last_day_of_month(this->year, this->month)) return false;
        if (this->hour > 23 || this->minute > 59 || this->second > 59) return false;
        return true;
    }

    bool DateStamp::operator == (const DateStamp& ds) const {
        return this->year == ds.year &&
               this->month == ds.month &&
               this->day == ds.day &&
               this->hour == ds.hour &&
               this->minute == ds.minute &&
               this->second == ds.second;
    }

    bool DateStamp::operator != (const DateStamp& ds) const {
        return !(*this == ds);
    }

    bool DateStamp::operator < (const DateStamp& ds) const {
        if (this->year != ds.year) return this->year < ds.year;
        if (this->month != ds.month) return this->month < ds.month;
        if (this->day != ds.day) return this->day < ds.day;
        if (this->hour != ds.hour) return this->hour < ds.hour;
        if (this->minute != ds.minute) return this->minute < ds.minute;
        return this->second < ds.second;
    }

    bool DateStamp::operator <= (const DateStamp& ds) const {
        return !(ds < *this);
    }

    bool DateStamp::operator > (const DateStamp& ds) const {
        return ds < *this;
    }

    bool DateStamp::operator >= (const DateStamp& ds) const {
        return !(*this < ds);
    }

    void DateStamp::str(ostream& out) const {
        (this->year >= 0 && this->year <= 9999) ? out << string::fmt(fmt_04d, this->year) : out << "????";
        (this->month >= 1 && this->month <= 12) ? out << string::fmt(fmt_02d, this->month) : out << "??";
        (this->day >= 1 && this->day <= 31)     ? out << string::fmt(fmt_02d, this->day)   : out << "??";
        out << "T";
        (this->hour < 24)   ? out << string::fmt(fmt_02d, this->hour)   : out << "??";
        (this->minute < 60) ? out << string::fmt(fmt_02d, this->minute) : out << "??";
        (this->second < 60) ? out << string::fmt(fmt_02d, this->second) : out << "??";
    }

    DateTime::Day DateStamp::getWeekDay(int64_t days) {
        unsigned weekday = weekday_from_days(days);
        if (weekday == 0) weekday = 7;
        return static_cast<DateTime::Day>(weekday);
    }

    DateTime::Day DateStamp::dayOfWeek() const {
        return getWeekDay(days_from_civil(this->year, this->month, this->day));
    }

    unsigned DateStamp::weekNo(DateTime::Day wkst) const {
        // RFC 5545 §3.3.10: Week 1 is the first week containing at least 4 days in the new year.
        auto week1StartDays = [wkst](int y) -> int64_t {
            int64_t jan1 = days_from_civil(y, 1, 1);
            DateTime::Day jan1Dow = getWeekDay(jan1);
            // Offset of jan1 within its week starting at wkst: [0..6]
            unsigned offset = DateTime::daysUntil(wkst, jan1Dow);
            // Days remaining in jan1's week (including jan1) = 7 - offset
            if (7u - offset >= 4u) {
                return jan1 - static_cast<int64_t>(offset);
            }
            return jan1 + static_cast<int64_t>(7u - offset);
        };

        int64_t days = days_from_civil(this->year, this->month, this->day);
        int64_t w1This = week1StartDays(this->year);
        if (days < w1This) {
            int64_t w1Prev = week1StartDays(this->year - 1);
            return static_cast<unsigned>((days - w1Prev) / 7LL + 1LL);
        }
        int64_t w1Next = week1StartDays(this->year + 1);
        if (days >= w1Next) {
            return 1u;
        }
        return static_cast<unsigned>((days - w1This) / 7LL + 1LL);
    }

    unsigned DateStamp::dayOfYear() const {
        return static_cast<unsigned>(
            days_from_civil(this->year, this->month, this->day) -
            days_from_civil(this->year, 1, 1) + 1LL);
    }

    unsigned DateStamp::daysInMonth() const {
        return last_day_of_month(this->year, this->month);
    }

    unsigned DateStamp::daysInYear() const {
        return is_leap(this->year) ? 366u : 365u;
    }

    void DateStamp::setWeekNo(unsigned n, DateTime::Day wkst) {
        if (n == 0) n = 1;
        int64_t jan1 = days_from_civil(this->year, 1, 1);
        DateTime::Day jan1Dow = getWeekDay(jan1);
        unsigned offset = DateTime::daysUntil(wkst, jan1Dow);
        int64_t w1Start = (7u - offset >= 4u)
            ? (jan1 - static_cast<int64_t>(offset))
            : (jan1 + static_cast<int64_t>(7u - offset));
        int64_t target = w1Start + static_cast<int64_t>(n - 1u) * 7LL;
        auto ymd = civil_from_days(target);
        this->year = std::get<0>(ymd);
        this->month = std::get<1>(ymd);
        this->day = std::get<2>(ymd);
    }

    void DateStamp::incSecond(unsigned n) {
        uint64_t total = static_cast<uint64_t>(this->second) + n;
        if (total >= 60u) {
            this->incMinute(static_cast<unsigned>(total / 60u));
            this->second = static_cast<unsigned>(total % 60u);
        } else {
            this->second = static_cast<unsigned>(total);
        }
    }

    void DateStamp::incMinute(unsigned n) {
        uint64_t total = static_cast<uint64_t>(this->minute) + n;
        if (total >= 60u) {
            this->incHour(static_cast<unsigned>(total / 60u));
            this->minute = static_cast<unsigned>(total % 60u);
        } else {
            this->minute = static_cast<unsigned>(total);
        }
    }

    void DateStamp::incHour(unsigned n) {
        uint64_t total = static_cast<uint64_t>(this->hour) + n;
        if (total >= 24u) {
            this->incDay(static_cast<unsigned>(total / 24u));
            this->hour = static_cast<unsigned>(total % 24u);
        } else {
            this->hour = static_cast<unsigned>(total);
        }
    }

    void DateStamp::decDay(unsigned n) {
        if (n == 0) return;
        int64_t days = days_from_civil(this->year, this->month, this->day) - static_cast<int64_t>(n);
        auto ymd = civil_from_days(days);
        this->year = std::get<0>(ymd);
        this->month = std::get<1>(ymd);
        this->day = std::get<2>(ymd);
    }

    void DateStamp::incDay(unsigned n) {
        if (n == 0) return;
        int64_t days = days_from_civil(this->year, this->month, this->day) + static_cast<int64_t>(n);
        auto ymd = civil_from_days(days);
        this->year = std::get<0>(ymd);
        this->month = std::get<1>(ymd);
        this->day = std::get<2>(ymd);
    }

    void DateStamp::incWeek(unsigned n, DateTime::Day wkst) {
        if (n == 0) return;
        DateTime::Day dow = this->dayOfWeek();
        unsigned toNextWkst = DateTime::daysUntil(dow, wkst);
        unsigned totalDays = toNextWkst + 7u * (n - (dow == wkst ? 0u : 1u));
        this->incDay(totalDays);
    }

    void DateStamp::decMonth(unsigned n) {
        if (n == 0) return;
        int64_t totalMonths = static_cast<int64_t>(this->year) * 12LL +
                              static_cast<int64_t>(this->month - 1u) -
                              static_cast<int64_t>(n);
        int64_t newYear = (totalMonths >= 0) ? (totalMonths / 12LL) : ((totalMonths - 11LL) / 12LL);
        int64_t newMonth = totalMonths - newYear * 12LL;
        this->year = static_cast<int>(newYear);
        this->month = static_cast<unsigned>(newMonth + 1LL);
    }

    void DateStamp::incMonth(unsigned n) {
        if (n == 0) return;
        int64_t totalMonths = static_cast<int64_t>(this->year) * 12LL +
                              static_cast<int64_t>(this->month - 1u) +
                              static_cast<int64_t>(n);
        int64_t newYear = totalMonths / 12LL;
        int64_t newMonth = totalMonths % 12LL;
        this->year = static_cast<int>(newYear);
        this->month = static_cast<unsigned>(newMonth + 1LL);
    }

    void DateStamp::incYear(unsigned n) {
        this->year += static_cast<int>(n);
    }
}

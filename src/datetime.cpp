/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/datecalc.h"
#include "uICAL/datetime.h"
#include "uICAL/epochtime.h"
#include "uICAL/datestamp.h"
#include "uICAL/dateperiod.h"
#include "uICAL/tz.h"
#include "uICAL/tzmap.h"

namespace uICAL {
    DateTime::DateTime()
    : tz(TZ::undef())
    , dateOnly(false)
    , epochtime()
    {}

    DateTime::DateTime(const DateStamp& ds, const TZ_ptr& tz)
    : tz(tz ? tz : TZ::unaware())
    , dateOnly(false)
    {
        this->construct(ds, this->tz);
    }

    DateTime::DateTime(const DateStamp& ds, const TZ_ptr& tz, bool dateOnly)
    : tz(tz ? tz : TZ::unaware())
    , dateOnly(dateOnly)
    {
        this->construct(ds, this->tz);
    }

    DateTime::DateTime(const string& datetime)
    : tz(TZ::undef())
    , dateOnly(false)
    {
        this->construct(datetime, nullptr);
    }

    DateTime::DateTime(const string& datetime, const TZMap_ptr& tzmap)
    : tz(TZ::undef())
    , dateOnly(false)
    {
        this->construct(datetime, tzmap);
    }

    DateTime::DateTime(const string& datetime, const string& tzid, const TZMap_ptr& tzmap)
    : tz(TZ::undef())
    , dateOnly(false)
    {
        if (!DateTime::parse(datetime, tzid, tzmap, *this, false)) {
            #if UICAL_EXCEPTIONS_ENABLED
                throw ValueError(string("Bad datetime: \"") + datetime + "\" (TZID=\"" + tzid + "\")");
            #endif
        }
    }

    DateTime::DateTime(seconds_t epochSeconds)
    : tz(TZ::utc())
    , dateOnly(false)
    , epochtime(epochSeconds)
    {}

    DateTime::DateTime(seconds_t epochSeconds, const TZ_ptr& tz)
    : tz(tz ? tz : TZ::utc())
    , dateOnly(false)
    , epochtime(epochSeconds)
    {}

    DateTime::DateTime(seconds_t epochSeconds, const TZ_ptr& tz, bool dateOnly)
    : tz(tz ? tz : TZ::unaware())
    , dateOnly(dateOnly)
    , epochtime(epochSeconds)
    {}

    bool DateTime::parse(const string& value,
                         const string& tzid,
                         const TZMap_ptr& tzmap,
                         DateTime& out,
                         bool ignoreUnknownTZID) {
        if (value.length() == 8) {
            // RFC 5545 DATE (all-day, floating)
            DateStamp ds;
            if (!DateStamp::parse(value + "T000000", ds)) {
                return false;
            }
            out = DateTime(ds, TZ::unaware(), true);
            return true;
        }

        if (value.length() < 15) {
            return false;
        }

        DateStamp ds;
        if (!DateStamp::parse(value.substr(0, 15), ds)) {
            return false;
        }

        string suffix = (value.length() > 15) ? value.substr(15) : string();
        TZ_ptr resolvedTz;

        if (!suffix.empty()) {
            if (suffix.equals_icase("Z")) {
                resolvedTz = TZ::utc();
            } else {
                int off = 0;
                if (tzmap && !tzmap->findId(suffix).empty()) {
                    resolvedTz = new_ptr<TZ>(suffix, tzmap);
                } else if (TZ::parseOffset(suffix, off)) {
                    resolvedTz = (off == 0) ? TZ::utc() : new_ptr<TZ>(off);
                } else if (ignoreUnknownTZID) {
                    resolvedTz = TZ::unaware();
                } else {
                    return false;
                }
            }
        } else if (!tzid.empty()) {
            if (tzid.equals_icase("Z") || tzid.equals_icase("UTC") || tzid.equals_icase("Etc/UTC")) {
                resolvedTz = TZ::utc();
            } else {
                int off = 0;
                if (tzmap && !tzmap->findId(tzid).empty()) {
                    resolvedTz = new_ptr<TZ>(tzid, tzmap);
                } else if (TZ::parseOffset(tzid, off)) {
                    resolvedTz = (off == 0) ? TZ::utc() : new_ptr<TZ>(off);
                } else if (ignoreUnknownTZID) {
                    resolvedTz = TZ::unaware();
                } else {
                    return false;
                }
            }
        } else {
            resolvedTz = TZ::unaware();
        }

        out = DateTime(ds, resolvedTz, false);
        return true;
    }

    void DateTime::construct(const string& datetime, const TZMap_ptr& tzmap) {
        if (!DateTime::parse(datetime, string(), tzmap, *this, false)) {
            #if UICAL_EXCEPTIONS_ENABLED
                throw ValueError(string("Bad datetime: \"") + datetime + "\"");
            #endif
        }
    }

    void DateTime::construct(const DateStamp& ds, const TZ_ptr& tz) {
        this->tz = tz ? tz : TZ::unaware();
        this->epochtime = EpochTime(
            ds.year, ds.month, ds.day, ds.hour, ds.minute, ds.second,
            this->tz
        );
    }

    bool DateTime::valid() const {
        return this->epochtime.valid();
    }

    bool DateTime::isDateOnly() const {
        return this->dateOnly;
    }

    seconds_t DateTime::epochSeconds() const {
        return this->epochtime.epochSeconds;
    }

    DateStamp DateTime::datestamp() const {
        return this->datestamp(this->tz);
    }

    DateStamp DateTime::datestamp(const TZ_ptr& targetTz) const {
        auto ymdhms = this->epochtime.ymdhms(targetTz);
        return DateStamp(
            std::get<0>(ymdhms), std::get<1>(ymdhms), std::get<2>(ymdhms),
            std::get<3>(ymdhms), std::get<4>(ymdhms), std::get<5>(ymdhms)
        );
    }

    void DateTime::assert_awareness(const DateTime& other, const string& msg) const {
        // Floating (date-only or unaware local) times are allowed to compare against aware bounds
        if (this->isDateOnly() || other.isDateOnly()) {
            return;
        }
        if (!this->tz || !other.tz) {
            return;
        }
        if (!this->tz->is_aware() || !other.tz->is_aware()) {
            return;
        }
        (void)msg;
    }

    DatePeriod DateTime::operator - (const DateTime& other) const {
        this->assert_awareness(other, "-");
        return DatePeriod(this->epochtime.epochSeconds - other.epochtime.epochSeconds);
    }

    DateTime DateTime::operator + (const DatePeriod& dp) const {
        return DateTime(this->epochtime.epochSeconds + dp.totalSeconds(), this->tz, this->isDateOnly());
    }

    DateTime DateTime::operator - (const DatePeriod& dp) const {
        return DateTime(this->epochtime.epochSeconds - dp.totalSeconds(), this->tz, this->isDateOnly());
    }

    bool DateTime::operator > (const DateTime& other) const {
        this->assert_awareness(other, ">");
        return this->epochtime > other.epochtime;
    }

    bool DateTime::operator >= (const DateTime& other) const {
        this->assert_awareness(other, ">=");
        return this->epochtime >= other.epochtime;
    }

    bool DateTime::operator < (const DateTime& other) const {
        this->assert_awareness(other, "<");
        return this->epochtime < other.epochtime;
    }

    bool DateTime::operator <= (const DateTime& other) const {
        this->assert_awareness(other, "<=");
        return this->epochtime <= other.epochtime;
    }

    bool DateTime::operator == (const DateTime& other) const {
        this->assert_awareness(other, "==");
        return this->epochtime == other.epochtime;
    }

    bool DateTime::operator != (const DateTime& other) const {
        return !(*this == other);
    }

    void DateTime::str(ostream& out) const {
        auto ymdhms = this->epochtime.ymdhms(this->tz);

        out << string::fmt(fmt_04d, std::get<0>(ymdhms));
        out << string::fmt(fmt_02d, std::get<1>(ymdhms));
        out << string::fmt(fmt_02d, std::get<2>(ymdhms));
        out << "T";
        out << string::fmt(fmt_02d, std::get<3>(ymdhms));
        out << string::fmt(fmt_02d, std::get<4>(ymdhms));
        out << string::fmt(fmt_02d, std::get<5>(ymdhms));

        if (this->tz && this->tz->is_aware()) {
            out << this->tz->nameAtUTC(this->epochtime.epochSeconds);
        }
    }

    unsigned DateTime::daysUntil(DateTime::Day today, DateTime::Day then) {
        return static_cast<unsigned>(((int)today <= (int)then ? 0 : 7) + (int)then - (int)today);
    }

    int DateTime::daysUntil(DateTime::Day today, int index, DateTime::Day then, unsigned span) {
        if (index > 0) {
            int delta = static_cast<int>(daysUntil(today, then));
            return delta + (index - 1) * 7;
        }
        // Negative index: count backward from end of span (span - 1 is the last day offset)
        DateTime::Day lastDay = dayOfWeekAfter(today, span - 1u);
        int back = static_cast<int>(daysUntil(then, lastDay));
        return static_cast<int>(span - 1u) - back + (index + 1) * 7;
    }

    DateTime::Day DateTime::dayOfWeekAfter(DateTime::Day today, unsigned days) {
        return static_cast<DateTime::Day>(((static_cast<int>(today) - 1 + static_cast<int>(days)) % 7) + 1);
    }

    void DateTime::ensureAware(const DateTime& dt) {
        if (!this->valid() || !dt.valid()) {
            return;
        }
        if (dt.tz && dt.tz->is_aware() && (!this->tz || !this->tz->is_aware())) {
            // Reinterpret floating wall-clock in dt's timezone to preserve local time
            DateStamp ds = this->datestamp();
            this->epochtime = EpochTime(
                ds.year, ds.month, ds.day, ds.hour, ds.minute, ds.second,
                dt.tz
            );
            this->tz = dt.tz;
        }
    }

    ostream& operator << (ostream& out, const DateTime::Day& day) {
        if (day == DateTime::Day::MON) out << "MO";
        else if (day == DateTime::Day::TUE) out << "TU";
        else if (day == DateTime::Day::WED) out << "WE";
        else if (day == DateTime::Day::THU) out << "TH";
        else if (day == DateTime::Day::FRI) out << "FR";
        else if (day == DateTime::Day::SAT) out << "SA";
        else if (day == DateTime::Day::SUN) out << "SU";
        else out << "??";
        return out;
    }
}

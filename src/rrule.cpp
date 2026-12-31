/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/util.h"
#include "uICAL/logging.h"
#include "uICAL/rrule.h"
#include "uICAL/dateperiod.h"
#include "uICAL/tz.h"
#include "uICAL/datestamp.h"

namespace uICAL {
    RRule::RRule(PrivateTag, const DateTime& dtstart, InvalidDateMode mode)
    : dtstart(dtstart)
    , invalidDateMode(mode)
    , freq(Freq::NONE)
    , interval(1)
    , count(-1)
    , wkst(DateTime::Day::MON)
    {}

    RRule::RRule(const string& rrule, const DateTime& dtstart, InvalidDateMode invalidDateMode)
    : dtstart(dtstart)
    , invalidDateMode(invalidDateMode)
    , freq(Freq::NONE)
    , interval(1)
    , count(-1)
    , wkst(DateTime::Day::MON)
    {
        string err;
        const string effective = rrule.empty() ? string("FREQ=DAILY;COUNT=1") : rrule;
        if (!this->parseRRule(effective, &err)) {
            #if UICAL_EXCEPTIONS_ENABLED
                throw ParseError(err);
            #endif
        }
        log_trace("%s", this->as_str().c_str());
    }

    bool RRule::parse(const string& rrule,
                      const DateTime& dtstart,
                      RRule_ptr& out,
                      InvalidDateMode invalidDateMode,
                      string* errorMsg) {
        auto rr = std::shared_ptr<RRule>(new RRule(PrivateTag{}, dtstart, invalidDateMode));
        const string effective = rrule.empty() ? string("FREQ=DAILY;COUNT=1") : rrule;
        if (!rr->parseRRule(effective, errorMsg)) {
            out = nullptr;
            return false;
        }
        out = rr;
        return true;
    }

    bool RRule::parseRRule(const string& rrule, string* errorMsg) {
        bool ok = true;

        auto fail = [&](const string& msg) {
            ok = false;
            if (errorMsg) *errorMsg = msg;
        };

        rrule.tokenize(';', [&](const string& rawPart) {
            if (!ok || rawPart.empty()) return;

            size_t equals = rawPart.find('=');
            if (equals == string::npos || equals == 0 || equals + 1 >= rawPart.length()) {
                fail(string("Bad RRULE part: ") + rawPart);
                return;
            }

            string key = rawPart.substr(0, equals).to_upper();
            string value = rawPart.substr(equals + 1).to_upper();

            if (key == "FREQ") {
                if      (value == "SECONDLY") this->freq = Freq::SECONDLY;
                else if (value == "MINUTELY") this->freq = Freq::MINUTELY;
                else if (value == "HOURLY")   this->freq = Freq::HOURLY;
                else if (value == "DAILY")    this->freq = Freq::DAILY;
                else if (value == "WEEKLY")   this->freq = Freq::WEEKLY;
                else if (value == "MONTHLY")  this->freq = Freq::MONTHLY;
                else if (value == "YEARLY")   this->freq = Freq::YEARLY;
                else fail(string("Unknown RRULE:FREQ type: ") + value);
            } else if (key == "WKST") {
                if (!parseDay(value, this->wkst)) {
                    fail(string("Unknown day name: ") + value);
                }
            } else if (key == "INTERVAL") {
                int v = 0;
                if (!value.parse_int(v) || v < 1) {
                    fail(string("Invalid INTERVAL: ") + value);
                } else {
                    this->interval = v;
                }
            } else if (key == "UNTIL") {
                if (!this->parseDate(value, this->until)) {
                    fail(string("Invalid UNTIL: ") + value);
                }
            } else if (key == "COUNT") {
                int v = 0;
                if (!value.parse_int(v) || v < 0) {
                    fail(string("Invalid COUNT: ") + value);
                } else {
                    this->count = v;
                }
            } else if (key == "BYSECOND") {
                std::vector<int> raw;
                if (!toVectorStrict(value, raw)) { fail(string("Invalid BYSECOND: ") + value); return; }
                this->bySecond.clear();
                for (int v : raw) {
                    if (v < 0 || v > 59) { fail(string("BYSECOND out of range: ") + value); return; }
                    this->bySecond.push_back(static_cast<unsigned>(v));
                }
                std::sort(this->bySecond.begin(), this->bySecond.end());
                this->bySecond.erase(std::unique(this->bySecond.begin(), this->bySecond.end()), this->bySecond.end());
            } else if (key == "BYMINUTE") {
                std::vector<int> raw;
                if (!toVectorStrict(value, raw)) { fail(string("Invalid BYMINUTE: ") + value); return; }
                this->byMinute.clear();
                for (int v : raw) {
                    if (v < 0 || v > 59) { fail(string("BYMINUTE out of range: ") + value); return; }
                    this->byMinute.push_back(static_cast<unsigned>(v));
                }
                std::sort(this->byMinute.begin(), this->byMinute.end());
                this->byMinute.erase(std::unique(this->byMinute.begin(), this->byMinute.end()), this->byMinute.end());
            } else if (key == "BYHOUR") {
                std::vector<int> raw;
                if (!toVectorStrict(value, raw)) { fail(string("Invalid BYHOUR: ") + value); return; }
                this->byHour.clear();
                for (int v : raw) {
                    if (v < 0 || v > 23) { fail(string("BYHOUR out of range: ") + value); return; }
                    this->byHour.push_back(static_cast<unsigned>(v));
                }
                std::sort(this->byHour.begin(), this->byHour.end());
                this->byHour.erase(std::unique(this->byHour.begin(), this->byHour.end()), this->byHour.end());
            } else if (key == "BYDAY") {
                if (!this->parseByDay(value, this->byDay, errorMsg)) {
                    ok = false;
                }
            } else if (key == "BYWEEKNO") {
                std::vector<int> raw;
                if (!toVectorStrict(value, raw)) { fail(string("Invalid BYWEEKNO: ") + value); return; }
                this->byWeekNo.clear();
                for (int v : raw) {
                    if (v < 1 || v > 53) { fail(string("BYWEEKNO out of range: ") + value); return; }
                    this->byWeekNo.push_back(static_cast<unsigned>(v));
                }
                std::sort(this->byWeekNo.begin(), this->byWeekNo.end());
                this->byWeekNo.erase(std::unique(this->byWeekNo.begin(), this->byWeekNo.end()), this->byWeekNo.end());
            } else if (key == "BYMONTH") {
                std::vector<int> raw;
                if (!toVectorStrict(value, raw)) { fail(string("Invalid BYMONTH: ") + value); return; }
                this->byMonth.clear();
                for (int v : raw) {
                    if (v < 1 || v > 12) { fail(string("BYMONTH out of range: ") + value); return; }
                    this->byMonth.push_back(static_cast<unsigned>(v));
                }
                std::sort(this->byMonth.begin(), this->byMonth.end());
                this->byMonth.erase(std::unique(this->byMonth.begin(), this->byMonth.end()), this->byMonth.end());
            } else if (key == "BYMONTHDAY") {
                std::vector<int> raw;
                if (!toVectorStrict(value, raw)) { fail(string("Invalid BYMONTHDAY: ") + value); return; }
                for (int v : raw) {
                    if (v == 0 || v < -31 || v > 31) { fail(string("BYMONTHDAY out of range: ") + value); return; }
                }
                this->byMonthDay = std::move(raw);
            } else if (key == "BYYEARDAY") {
                std::vector<int> raw;
                if (!toVectorStrict(value, raw)) { fail(string("Invalid BYYEARDAY: ") + value); return; }
                for (int v : raw) {
                    if (v == 0 || v < -366 || v > 366) { fail(string("BYYEARDAY out of range: ") + value); return; }
                }
                this->byYearDay = std::move(raw);
            } else if (key == "BYSETPOS") {
                std::vector<int> raw;
                if (!toVectorStrict(value, raw)) { fail(string("Invalid BYSETPOS: ") + value); return; }
                for (int v : raw) {
                    if (v == 0 || v < -366 || v > 366) { fail(string("BYSETPOS out of range: ") + value); return; }
                }
                this->bySetPos = std::move(raw);
            } else if (key == "SKIP") {
                // RFC 7529 SKIP parameter
                if (value == "OMIT") this->invalidDateMode = InvalidDateMode::SKIP;
                else if (value == "BACKWARD") this->invalidDateMode = InvalidDateMode::BACKWARD;
                else log_warning("Unsupported RRULE SKIP value: %s", value.c_str());
            } else {
                // Gracefully ignore extension keys such as RFC 7529 RSCALE or X-*
                log_warning("Ignoring unknown RRULE key: %s", key.c_str());
            }
        });

        if (ok && this->freq == Freq::NONE) {
            fail("RRULE missing required FREQ");
        }
        return ok;
    }

    bool RRule::parseByDay(const string& value, Day_vector& out, string* errorMsg) const {
        out.clear();
        bool ok = true;
        value.tokenize(',', [&](const string& part) {
            if (!ok) return;
            if (part.length() < 2) {
                ok = false;
                if (errorMsg) *errorMsg = string("Bad BYDAY token: ") + part;
                return;
            }
            int index = 0;
            if (part.length() > 2) {
                string prefix = part.substr(0, part.length() - 2);
                if (!prefix.parse_int(index) || index == 0 || index < -53 || index > 53) {
                    ok = false;
                    if (errorMsg) *errorMsg = string("Bad BYDAY ordinal: ") + part;
                    return;
                }
            }
            DateTime::Day day = DateTime::Day::NONE;
            string dayCode = part.substr(part.length() - 2, 2);
            if (!parseDay(dayCode, day)) {
                ok = false;
                if (errorMsg) *errorMsg = string("Unknown day name: ") + dayCode;
                return;
            }
            out.push_back(Day_pair(index, day));
        });
        return ok && !out.empty();
    }

    bool RRule::parseDay(const string& value, DateTime::Day& out) {
        if (value == "SU") { out = DateTime::Day::SUN; return true; }
        if (value == "MO") { out = DateTime::Day::MON; return true; }
        if (value == "TU") { out = DateTime::Day::TUE; return true; }
        if (value == "WE") { out = DateTime::Day::WED; return true; }
        if (value == "TH") { out = DateTime::Day::THU; return true; }
        if (value == "FR") { out = DateTime::Day::FRI; return true; }
        if (value == "SA") { out = DateTime::Day::SAT; return true; }
        return false;
    }

    bool RRule::parseDate(const string& value, DateTime& out) const {
        DateTime dt;
        if (!DateTime::parse(value, string(), nullptr, dt, true)) {
            return false;
        }
        // If UNTIL is date-only while DTSTART is timed, treat UNTIL as end-of-day (23:59:59)
        if (dt.isDateOnly() && !this->dtstart.isDateOnly()) {
            dt = dt + DatePeriod(86399);
        }
        dt.ensureAware(this->dtstart);
        out = dt;
        return true;
    }

    const char* RRule::dayAsString(DateTime::Day day) {
        switch (day) {
            case DateTime::Day::MON: return "MO";
            case DateTime::Day::TUE: return "TU";
            case DateTime::Day::WED: return "WE";
            case DateTime::Day::THU: return "TH";
            case DateTime::Day::FRI: return "FR";
            case DateTime::Day::SAT: return "SA";
            case DateTime::Day::SUN: return "SU";
            default:                 return "??";
        }
    }

    const char* RRule::frequencyAsString(Freq freq) {
        switch (freq) {
            case Freq::SECONDLY: return "SECONDLY";
            case Freq::MINUTELY: return "MINUTELY";
            case Freq::HOURLY:   return "HOURLY";
            case Freq::DAILY:    return "DAILY";
            case Freq::WEEKLY:   return "WEEKLY";
            case Freq::MONTHLY:  return "MONTHLY";
            case Freq::YEARLY:   return "YEARLY";
            default:             return "NONE";
        }
    }

    void RRule::exclude(const DateTime& exclude) {
        DateTime dt = exclude;
        dt.ensureAware(this->dtstart);
        this->excludes.push_back(dt);
    }

    bool RRule::excluded(const DateTime& now) const {
        for (const auto& ex : this->excludes) {
            if (ex == now) return true;
        }
        return false;
    }

    void RRule::str(ostream& out) const {
        out << "RRULE:";
        Joiner values(';');

        values.out() << "FREQ=" << frequencyAsString(this->freq);
        values.next();

        if (this->interval > 0) {
            values.out() << "INTERVAL=" << this->interval;
            values.next();
        }

        if (this->count >= 0) {
            values.out() << "COUNT=" << this->count;
            values.next();
        }

        values.out() << "WKST=" << dayAsString(this->wkst);
        values.next();

        if (!this->byDay.empty()) {
            Joiner days(',');
            for (const Day_pair& id : this->byDay) {
                if (id.first != 0) days.out() << id.first;
                days.out() << dayAsString(id.second);
                days.next();
            }
            values.out() << "BYDAY=";
            days.str(values.out());
            values.next();
        }

        if (this->until.valid()) {
            values.out() << "UNTIL=" << this->until;
            values.next();
        }

        if (!this->bySecond.empty())   { values.out() << "BYSECOND="   << this->bySecond;   values.next(); }
        if (!this->byMinute.empty())   { values.out() << "BYMINUTE="   << this->byMinute;   values.next(); }
        if (!this->byHour.empty())     { values.out() << "BYHOUR="     << this->byHour;     values.next(); }
        if (!this->byMonthDay.empty()) { values.out() << "BYMONTHDAY=" << this->byMonthDay; values.next(); }
        if (!this->byMonth.empty())    { values.out() << "BYMONTH="    << this->byMonth;    values.next(); }
        if (!this->byYearDay.empty())  { values.out() << "BYYEARDAY="  << this->byYearDay;  values.next(); }
        if (!this->byWeekNo.empty())   { values.out() << "BYWEEKNO="   << this->byWeekNo;   values.next(); }
        if (!this->bySetPos.empty())   { values.out() << "BYSETPOS="   << this->bySetPos;   values.next(); }

        values.str(out);
    }

    ostream& operator << (ostream& out, const RRule::Day_pair& dp) {
        if (dp.first != 0) out << dp.first;
        out << dp.second;
        return out;
    }
}

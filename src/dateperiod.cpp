/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/datecalc.h"
#include "uICAL/dateperiod.h"

namespace uICAL {
    DatePeriod::DatePeriod()
    : spanSeconds(0)
    {}

    DatePeriod::DatePeriod(seconds_t seconds)
    : spanSeconds(seconds)
    {}

    bool DatePeriod::parse(const string& dur, DatePeriod& out) {
        const char* p = dur.c_str();
        if (!p || *p == '\0') return false;

        bool neg = false;
        if (*p == '-') {
            neg = true;
            ++p;
        } else if (*p == '+') {
            ++p;
        }
        if (*p != 'P' && *p != 'p') return false;
        ++p;
        if (*p == '\0') return false;

        bool inTime = false;
        bool sawAny = false;
        seconds_t total = 0;

        while (*p != '\0') {
            if (*p == 'T' || *p == 't') {
                if (inTime) return false;
                inTime = true;
                ++p;
                continue;
            }
            if (*p < '0' || *p > '9') return false;
            seconds_t num = 0;
            while (*p >= '0' && *p <= '9') {
                if (num > 10000000000LL) return false;
                num = num * 10 + (*p - '0');
                ++p;
            }
            char unit = *p;
            if (unit == '\0') return false;
            if (unit >= 'a' && unit <= 'z') unit = static_cast<char>(unit - ('a' - 'A'));
            ++p;

            if (!inTime) {
                if (unit == 'W') {
                    total += num * 7LL * 86400LL;
                } else if (unit == 'D') {
                    total += num * 86400LL;
                } else {
                    return false;
                }
            } else {
                if (unit == 'H') {
                    total += num * 3600LL;
                } else if (unit == 'M') {
                    total += num * 60LL;
                } else if (unit == 'S') {
                    total += num;
                } else {
                    return false;
                }
            }
            sawAny = true;
        }

        if (!sawAny) return false;
        out = DatePeriod(neg ? -total : total);
        return true;
    }

    seconds_t DatePeriod::totalSeconds() const {
        return this->spanSeconds;
    }

    void DatePeriod::str(ostream& out) const {
        seconds_t s = this->spanSeconds;
        if (s < 0) {
            out << "-";
            s = -s;
        }
        auto dhms = to_dhms(s);
        int64_t days = std::get<0>(dhms);
        unsigned hours = std::get<1>(dhms);
        unsigned mins = std::get<2>(dhms);
        unsigned secs = std::get<3>(dhms);

        out << "P";
        if (days > 0) out << static_cast<long long int>(days) << "D";
        if (hours > 0 || mins > 0 || secs > 0 || days == 0) {
            out << "T";
            if (hours > 0) out << hours << "H";
            if (mins > 0) out << mins << "M";
            if (secs > 0 || (days == 0 && hours == 0 && mins == 0)) out << secs << "S";
        }
    }
}

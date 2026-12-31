/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/logging.h"
#include "uICAL/tz.h"
#include "uICAL/datestamp.h"
#include "uICAL/epochtime.h"
#include "uICAL/tzmap.h"

namespace uICAL {

    TZ_ptr TZ::undef() {
        static TZ_ptr UNDEF = new_ptr<TZ>();
        return UNDEF;
    }

    TZ_ptr TZ::unaware() {
        static TZ_ptr UNAWARE = []() {
            TZ_ptr tz = new_ptr<TZ>();
            tz->defined = true;
            tz->aware = false;
            tz->offsetMins = 0;
            return tz;
        }();
        return UNAWARE;
    }

    TZ_ptr TZ::utc() {
        static TZ_ptr UTC = new_ptr<TZ>(0);
        return UTC;
    }

    TZ::TZ()
    : defined(false)
    , aware(false)
    , offsetMins(0)
    , idmap(nullptr)
    , id()
    {}

    TZ::TZ(int offsetMins)
    : defined(true)
    , aware(true)
    , offsetMins(offsetMins)
    , idmap(nullptr)
    , id()
    {}

    TZ::TZ(const string& tz)
    : defined(true)
    , aware(true)
    , offsetMins(0)
    , idmap(nullptr)
    , id()
    {
        this->offsetMins = TZ::parseOffset(tz);
    }

    TZ::TZ(const string& tz, const TZMap_ptr& tzmap)
    : defined(true)
    , aware(true)
    , offsetMins(0)
    , idmap(tzmap)
    , id()
    {
        if (this->idmap) {
            string found = this->idmap->findId(tz);
            if (!found.empty()) {
                this->id = found;
                return;
            }
        }
        this->idmap = nullptr;
        this->offsetMins = TZ::parseOffset(tz);
    }

    bool TZ::is_defined() const {
        return this->defined;
    }

    bool TZ::is_aware() const {
        return this->aware;
    }

    bool TZ::parseOffset(const string& tz, int& offsetMinsOut) {
        if (tz.equals_icase("Z") || tz.equals_icase("UTC")) {
            offsetMinsOut = 0;
            return true;
        }
        const size_t len = tz.length();
        if (len != 5 && len != 7) {
            return false;
        }
        const char* s = tz.c_str();
        if (s[0] != '+' && s[0] != '-') {
            return false;
        }
        for (size_t i = 1; i < len; ++i) {
            if (s[i] < '0' || s[i] > '9') {
                return false;
            }
        }
        int tzH = (s[1] - '0') * 10 + (s[2] - '0');
        int tzM = (s[3] - '0') * 10 + (s[4] - '0');
        int tzS = (len == 7) ? ((s[5] - '0') * 10 + (s[6] - '0')) : 0;
        if (tzH > 23 || tzM > 59 || tzS > 59) {
            return false;
        }
        int offset = tzH * 60 + tzM;
        if (s[0] == '-') {
            offset = -offset;
        }
        offsetMinsOut = offset;
        return true;
    }

    bool TZ::parse(const string& tz, TZ& out) {
        int off = 0;
        if (!TZ::parseOffset(tz, off)) {
            return false;
        }
        out = TZ(off);
        return true;
    }

    int TZ::parseOffset(const string& tz) {
        int off = 0;
        if (!TZ::parseOffset(tz, off)) {
            #if UICAL_EXCEPTIONS_ENABLED
                throw ValueError(string("Bad timezone: \"") + tz + "\"");
            #else
                return 0;
            #endif
        }
        return off;
    }

    void TZ::offsetAsString(ostream& out, int offsetMins) {
        if (offsetMins == 0) {
            out << "Z";
            return;
        }
        if (offsetMins < 0) {
            out << "-";
            offsetMins = -offsetMins;
        } else {
            out << "+";
        }
        out << string::fmt(fmt_02d, offsetMins / 60);
        out << string::fmt(fmt_02d, offsetMins % 60);
    }

    int TZ::offset() const {
        if (!this->id.empty() && this->idmap) {
            return this->idmap->getOffset(this->id);
        }
        if (!this->defined) {
            log_warning("%s", "TZ::offset() called on undefined timezone");
            return 0;
        }
        return this->offsetMins;
    }

    int TZ::offsetAtUTC(seconds_t utcTimestamp) const {
        if (!this->id.empty() && this->idmap) {
            return this->idmap->getOffsetAtUTC(this->id, utcTimestamp);
        }
        return this->offset();
    }

    string TZ::nameAtUTC(seconds_t utcTimestamp) const {
        if (!this->id.empty() && this->idmap) {
            return this->idmap->getNameAtUTC(this->id, utcTimestamp);
        }
        ostream out;
        this->str(out);
        return out.str();
    }

    seconds_t TZ::toUTC(seconds_t localTimestamp) const {
        if (!this->aware) {
            return localTimestamp;
        }
        if (!this->id.empty() && this->idmap) {
            return this->idmap->localToUTC(this->id, localTimestamp);
        }
        return localTimestamp - static_cast<seconds_t>(this->offset()) * 60LL;
    }

    seconds_t TZ::fromUTC(seconds_t utcTimestamp) const {
        if (!this->aware) {
            return utcTimestamp;
        }
        if (!this->id.empty() && this->idmap) {
            return this->idmap->utcToLocal(this->id, utcTimestamp);
        }
        return utcTimestamp + static_cast<seconds_t>(this->offset()) * 60LL;
    }

    void TZ::str(ostream& out) const {
        if (!this->id.empty() && this->idmap) {
            out << this->idmap->getName(this->id);
            return;
        }
        if (!this->defined) {
            log_warning("%s", "TZ::str() called on undefined timezone");
            return;
        }
        if (!this->aware) {
            return;
        }
        TZ::offsetAsString(out, this->offsetMins);
    }
}

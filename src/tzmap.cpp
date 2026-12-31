/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/datecalc.h"
#include "uICAL/datestamp.h"
#include "uICAL/tzmap.h"
#include "uICAL/tz.h"
#include "uICAL/vline.h"
#include "uICAL/vobject.h"

namespace uICAL {
    namespace {
        unsigned parseDowCode(const string& code) {
            if (code.equals_icase("MO")) return 1;
            if (code.equals_icase("TU")) return 2;
            if (code.equals_icase("WE")) return 3;
            if (code.equals_icase("TH")) return 4;
            if (code.equals_icase("FR")) return 5;
            if (code.equals_icase("SA")) return 6;
            if (code.equals_icase("SU")) return 7;
            return 0;
        }
    }

    TZMap::TZMap() = default;

    bool TZMap::parseObservance(const VObject_ptr& comp, Observance& out) {
        if (!comp) return false;

        VLine_ptr offsetToLine = comp->getPropertyByName("TZOFFSETTO");
        VLine_ptr offsetFromLine = comp->getPropertyByName("TZOFFSETFROM");
        if (!offsetToLine && !offsetFromLine) {
            return false;
        }

        int offTo = 0;
        int offFrom = 0;
        const string& toStr = offsetToLine ? offsetToLine->value : offsetFromLine->value;
        const string& fromStr = offsetFromLine ? offsetFromLine->value : offsetToLine->value;

        if (!TZ::parseOffset(toStr, offTo)) {
            return false;
        }
        if (!TZ::parseOffset(fromStr, offFrom)) {
            offFrom = offTo;
        }

        out.offsetTo = offTo;
        out.offsetFrom = offFrom;

        VLine_ptr nameLine = comp->getPropertyByName("TZNAME");
        out.name = (nameLine && !nameLine->value.empty()) ? nameLine->value : toStr;

        VLine_ptr dtStartLine = comp->getPropertyByName("DTSTART");
        if (dtStartLine && dtStartLine->value.length() >= 15) {
            DateStamp ds;
            if (DateStamp::parse(dtStartLine->value.substr(0, 15), ds)) {
                out.startYear = ds.year;
                out.startMonth = ds.month;
                out.startDay = ds.day;
                out.startHour = ds.hour;
                out.startMinute = ds.minute;
                out.startSecond = ds.second;
            }
        }

        VLine_ptr rruleLine = comp->getPropertyByName("RRULE");
        if (rruleLine && !rruleLine->value.empty()) {
            bool isYearly = false;
            rruleLine->value.tokenize(';', [&](const string& part) {
                size_t eq = part.find('=');
                if (eq == string::npos) return;
                string k = part.substr(0, eq).to_upper();
                string v = part.substr(eq + 1).to_upper();
                if (k == "FREQ" && v == "YEARLY") {
                    isYearly = true;
                } else if (k == "BYMONTH") {
                    int m = 0;
                    if (v.parse_int(m) && m >= 1 && m <= 12) {
                        out.ruleMonth = static_cast<unsigned>(m);
                    }
                } else if (k == "BYMONTHDAY") {
                    int d = 0;
                    if (v.parse_int(d) && d >= -31 && d <= 31 && d != 0) {
                        out.ruleByMonthDay = d;
                    }
                } else if (k == "BYDAY" && v.length() >= 2) {
                    string dowStr = v.substr(v.length() - 2, 2);
                    unsigned dow = parseDowCode(dowStr);
                    if (dow != 0) {
                        int nth = 1;
                        if (v.length() > 2) {
                            v.substr(0, v.length() - 2).parse_int(nth);
                        }
                        out.ruleByDayNth = nth;
                        out.ruleByDayDow = dow;
                    }
                }
            });
            if (isYearly) {
                out.hasRRule = true;
                if (out.ruleMonth == 0) {
                    out.ruleMonth = out.startMonth;
                }
            }
        }
        return true;
    }

    void TZMap::add(const VObject_ptr& timezone) {
        if (!timezone) return;
        VLine_ptr tzIdLine = timezone->getPropertyByName("TZID");
        if (!tzIdLine || tzIdLine->value.empty()) {
            return;
        }

        Entry entry;
        entry.id = tzIdLine->value;

        // Pick the latest (or RRULE-bearing) STANDARD observance
        auto standards = timezone->listObjects("STANDARD");
        for (const auto& comp : standards) {
            Observance obs;
            if (!parseObservance(comp, obs)) continue;
            if (!entry.hasStandard ||
                (obs.hasRRule && !entry.standard.hasRRule) ||
                (obs.hasRRule == entry.standard.hasRRule && obs.startYear >= entry.standard.startYear)) {
                entry.standard = obs;
                entry.hasStandard = true;
            }
        }

        // Pick the latest (or RRULE-bearing) DAYLIGHT observance
        auto daylights = timezone->listObjects("DAYLIGHT");
        for (const auto& comp : daylights) {
            Observance obs;
            if (!parseObservance(comp, obs)) continue;
            if (!entry.hasDaylight ||
                (obs.hasRRule && !entry.daylight.hasRRule) ||
                (obs.hasRRule == entry.daylight.hasRRule && obs.startYear >= entry.daylight.startYear)) {
                entry.daylight = obs;
                entry.hasDaylight = true;
            }
        }

        // If only DAYLIGHT was provided (unusual), promote it as fallback standard
        if (!entry.hasStandard && entry.hasDaylight) {
            entry.standard = entry.daylight;
            entry.hasStandard = true;
            entry.hasDaylight = false;
        }

        if (entry.hasStandard) {
            this->entries[entry.id] = entry;
        }
    }

    bool TZMap::add(const string& id, const string& name, const string& tz, Status* outStatus) {
        int off = 0;
        if (!TZ::parseOffset(tz, off)) {
            if (outStatus) {
                *outStatus = Status::error(ErrorCode::VALUE_ERROR, string("Bad timezone: \"") + tz + "\"");
            }
            return false;
        }
        Entry entry;
        entry.id = id;
        entry.hasStandard = true;
        entry.standard.offsetFrom = off;
        entry.standard.offsetTo = off;
        entry.standard.name = name.empty() ? tz : name;
        this->entries[id] = entry;
        if (outStatus) {
            *outStatus = Status::OK();
        }
        return true;
    }

    void TZMap::add(const string& id, const string& name, const string& tz) {
        Status st;
        if (!this->add(id, name, tz, &st)) {
            #if UICAL_EXCEPTIONS_ENABLED
                throw ValueError(st.message);
            #endif
        }
    }

    bool TZMap::hasId(const string& tzId) const {
        return this->entries.find(tzId) != this->entries.end();
    }

    string TZMap::findId(const string& nameOrId) const {
        // Exact TZID match first (prevents TZNAME collisions like GMT or GMT+10)
        auto it = this->entries.find(nameOrId);
        if (it != this->entries.end()) {
            return it->first;
        }
        // Fallback: match against STANDARD or DAYLIGHT TZNAME
        for (const auto& kv : this->entries) {
            if (kv.second.hasStandard && kv.second.standard.name == nameOrId) {
                return kv.first;
            }
            if (kv.second.hasDaylight && kv.second.daylight.name == nameOrId) {
                return kv.first;
            }
        }
        return string();
    }

    seconds_t TZMap::transitionLocalSeconds(const Observance& obs, int year) {
        unsigned month = (obs.hasRRule && obs.ruleMonth >= 1 && obs.ruleMonth <= 12)
                         ? obs.ruleMonth : obs.startMonth;
        if (month < 1 || month > 12) month = 1;
        unsigned dim = last_day_of_month(year, month);
        unsigned day = obs.startDay;

        if (obs.hasRRule) {
            if (obs.ruleByDayDow >= 1 && obs.ruleByDayDow <= 7 && obs.ruleByDayNth != 0) {
                if (obs.ruleByDayNth > 0) {
                    int64_t firstDay = days_from_civil(year, month, 1);
                    unsigned firstDow = weekday_from_days(firstDay);
                    if (firstDow == 0) firstDow = 7; // 1=MON..7=SUN
                    unsigned diff = (obs.ruleByDayDow >= firstDow)
                        ? (obs.ruleByDayDow - firstDow)
                        : (7u - firstDow + obs.ruleByDayDow);
                    unsigned candidate = 1u + diff + static_cast<unsigned>(obs.ruleByDayNth - 1) * 7u;
                    day = (candidate <= dim) ? candidate : dim;
                } else {
                    int64_t lastDay = days_from_civil(year, month, dim);
                    unsigned lastDow = weekday_from_days(lastDay);
                    if (lastDow == 0) lastDow = 7;
                    unsigned back = (lastDow >= obs.ruleByDayDow)
                        ? (lastDow - obs.ruleByDayDow)
                        : (7u - obs.ruleByDayDow + lastDow);
                    unsigned totalBack = back + static_cast<unsigned>(-obs.ruleByDayNth - 1) * 7u;
                    day = (totalBack < dim) ? (dim - totalBack) : 1u;
                }
            } else if (obs.ruleByMonthDay != 0) {
                if (obs.ruleByMonthDay > 0) {
                    day = static_cast<unsigned>(obs.ruleByMonthDay);
                    if (day > dim) day = dim;
                } else {
                    int resolved = static_cast<int>(dim) + obs.ruleByMonthDay + 1;
                    day = (resolved >= 1) ? static_cast<unsigned>(resolved) : 1u;
                }
            }
        }
        if (day < 1) day = 1;
        if (day > dim) day = dim;

        int64_t epochDays = days_from_civil(year, month, day);
        return to_seconds(epochDays, obs.startHour, obs.startMinute, obs.startSecond);
    }

    bool TZMap::isDaylightAtUTC(const Entry& entry, seconds_t utcSeconds) {
        if (!entry.hasDaylight || !entry.hasStandard) {
            return false;
        }
        if (!entry.daylight.hasRRule && !entry.standard.hasRRule) {
            // Static transition timestamps without recurrence
            seconds_t dstStart = to_seconds(
                days_from_civil(entry.daylight.startYear, entry.daylight.startMonth, entry.daylight.startDay),
                entry.daylight.startHour, entry.daylight.startMinute, entry.daylight.startSecond)
                - static_cast<seconds_t>(entry.daylight.offsetFrom) * 60LL;
            seconds_t stdStart = to_seconds(
                days_from_civil(entry.standard.startYear, entry.standard.startMonth, entry.standard.startDay),
                entry.standard.startHour, entry.standard.startMinute, entry.standard.startSecond)
                - static_cast<seconds_t>(entry.standard.offsetFrom) * 60LL;
            if (dstStart < stdStart) {
                return utcSeconds >= dstStart && utcSeconds < stdStart;
            }
            return utcSeconds >= dstStart || utcSeconds < stdStart;
        }

        auto dhms = to_dhms(utcSeconds);
        auto ymd = civil_from_days(std::get<0>(dhms));
        int year = std::get<0>(ymd);

        seconds_t dstTransUtc = transitionLocalSeconds(entry.daylight, year) -
                                static_cast<seconds_t>(entry.daylight.offsetFrom) * 60LL;
        seconds_t stdTransUtc = transitionLocalSeconds(entry.standard, year) -
                                static_cast<seconds_t>(entry.standard.offsetFrom) * 60LL;

        if (dstTransUtc < stdTransUtc) {
            // Northern hemisphere: DST starts in spring, ends in autumn
            return utcSeconds >= dstTransUtc && utcSeconds < stdTransUtc;
        }
        // Southern hemisphere: DST spans New Year's (starts in autumn, ends in spring)
        return utcSeconds < stdTransUtc || utcSeconds >= dstTransUtc;
    }

    bool TZMap::isDaylightAtLocal(const Entry& entry, seconds_t localSeconds) {
        if (!entry.hasDaylight || !entry.hasStandard) {
            return false;
        }
        auto dhms = to_dhms(localSeconds);
        auto ymd = civil_from_days(std::get<0>(dhms));
        int year = std::get<0>(ymd);

        seconds_t dstTransLocal = transitionLocalSeconds(entry.daylight, year);
        seconds_t stdTransLocal = transitionLocalSeconds(entry.standard, year);

        if (dstTransLocal < stdTransLocal) {
            return localSeconds >= dstTransLocal && localSeconds < stdTransLocal;
        }
        return localSeconds < stdTransLocal || localSeconds >= dstTransLocal;
    }

    int TZMap::getOffset(const string& tzId) const {
        auto it = this->entries.find(tzId);
        if (it == this->entries.end() || !it->second.hasStandard) {
            return 0;
        }
        return it->second.standard.offsetTo;
    }

    string TZMap::getName(const string& tzId) const {
        auto it = this->entries.find(tzId);
        if (it == this->entries.end() || !it->second.hasStandard) {
            return string();
        }
        return it->second.standard.name;
    }

    int TZMap::getOffsetAtUTC(const string& tzId, seconds_t utcSeconds) const {
        auto it = this->entries.find(tzId);
        if (it == this->entries.end() || !it->second.hasStandard) {
            return 0;
        }
        if (isDaylightAtUTC(it->second, utcSeconds)) {
            return it->second.daylight.offsetTo;
        }
        return it->second.standard.offsetTo;
    }

    string TZMap::getNameAtUTC(const string& tzId, seconds_t utcSeconds) const {
        auto it = this->entries.find(tzId);
        if (it == this->entries.end() || !it->second.hasStandard) {
            return string();
        }
        if (isDaylightAtUTC(it->second, utcSeconds)) {
            return it->second.daylight.name;
        }
        return it->second.standard.name;
    }

    seconds_t TZMap::localToUTC(const string& tzId, seconds_t localSeconds) const {
        auto it = this->entries.find(tzId);
        if (it == this->entries.end() || !it->second.hasStandard) {
            return localSeconds;
        }
        int offMins = isDaylightAtLocal(it->second, localSeconds)
                      ? it->second.daylight.offsetTo
                      : it->second.standard.offsetTo;
        return localSeconds - static_cast<seconds_t>(offMins) * 60LL;
    }

    seconds_t TZMap::utcToLocal(const string& tzId, seconds_t utcSeconds) const {
        int offMins = this->getOffsetAtUTC(tzId, utcSeconds);
        return utcSeconds + static_cast<seconds_t>(offMins) * 60LL;
    }

    void TZMap::str(ostream& out) const {
        for (const auto& kv : this->entries) {
            out << kv.first << " : " << kv.second.standard.name << " : ";
            TZ::offsetAsString(out, kv.second.standard.offsetTo);
            if (kv.second.hasDaylight) {
                out << " (DST: " << kv.second.daylight.name << " ";
                TZ::offsetAsString(out, kv.second.daylight.offsetTo);
                out << ")";
            }
            out << uICAL::endl;
        }
    }
}

/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/util.h"
#include "uICAL/error.h"
#include "uICAL/logging.h"
#include "uICAL/datetime.h"
#include "uICAL/dateperiod.h"
#include "uICAL/rrule.h"
#include "uICAL/vevent.h"
#include "uICAL/vline.h"
#include "uICAL/vobject.h"

namespace uICAL {
    namespace {
        void parseDateListProperty(const std::vector<VLine_ptr>& lines,
                                   const TZMap_ptr& tzmap,
                                   const DateTime& dtstart,
                                   bool ignoreUnknownTZID,
                                   std::vector<DateTime>& out) {
            for (const auto& line : lines) {
                if (!line || line->value.empty()) continue;
                string tzid = line->getParam("TZID");
                line->value.tokenize(',', [&](const string& token) {
                    if (token.empty()) return;
                    DateTime dt;
                    if (DateTime::parse(token, tzid, tzmap, dt, ignoreUnknownTZID)) {
                        dt.ensureAware(dtstart);
                        out.push_back(dt);
                    }
                });
            }
        }
    }

    VEvent::VEvent(const VObject_ptr& obj, const TZMap_ptr& tzmap, const ParseOptions& opts)
    : cancelled(false)
    {
        VEvent_ptr tmp;
        string err;
        if (!VEvent::parse(obj, tzmap, tmp, opts, &err)) {
            #if UICAL_EXCEPTIONS_ENABLED
                throw ValueError(err);
            #endif
            return;
        }
        *this = *tmp;
    }

    bool VEvent::parse(const VObject_ptr& obj,
                       const TZMap_ptr& tzmap,
                       VEvent_ptr& out,
                       const ParseOptions& opts,
                       string* errorMsg) {
        out = nullptr;
        if (!obj) {
            if (errorMsg) *errorMsg = "Null VEVENT object";
            return false;
        }

        VLine_ptr dtStart = obj->getPropertyByName("DTSTART");
        if (!dtStart) {
            if (errorMsg) *errorMsg = "VEVENT missing required DTSTART property";
            return false;
        }

        auto ev = new_ptr<VEvent>();

        // Parse DTSTART with its own TZID
        string startTzid = dtStart->getParam("TZID");
        if (!DateTime::parse(dtStart->value, startTzid, tzmap, ev->start, opts.ignoreUnknownTZID)) {
            if (errorMsg) {
                *errorMsg = string("Bad DTSTART: \"") + dtStart->value + "\"";
            }
            return false;
        }

        // Parse DTEND (with its OWN TZID), else DURATION, else RFC default
        VLine_ptr dtEnd = obj->getPropertyByName("DTEND");
        VLine_ptr durationLine = obj->getPropertyByName("DURATION");
        if (dtEnd) {
            string endTzid = dtEnd->getParam("TZID");
            if (!DateTime::parse(dtEnd->value, endTzid, tzmap, ev->end, opts.ignoreUnknownTZID)) {
                if (errorMsg) {
                    *errorMsg = string("Bad DTEND: \"") + dtEnd->value + "\"";
                }
                return false;
            }
            if (ev->end < ev->start) {
                ev->end = ev->start;
            }
        } else if (durationLine) {
            DatePeriod dp;
            if (DatePeriod::parse(durationLine->value, dp) && dp.totalSeconds() >= 0) {
                ev->end = ev->start + dp;
            } else {
                seconds_t defaultDur = ev->start.isDateOnly() ? 86400 : 3600;
                ev->end = ev->start + DatePeriod(defaultDur);
            }
        } else {
            seconds_t defaultDur = ev->start.isDateOnly() ? 86400 : 3600;
            ev->end = ev->start + DatePeriod(defaultDur);
        }

        // UID, SUMMARY, LOCATION, STATUS, RECURRENCE-ID
        if (VLine_ptr uidLine = obj->getPropertyByName("UID")) {
            ev->uid = uidLine->value;
        }
        if (VLine_ptr summaryLine = obj->getPropertyByName("SUMMARY")) {
            ev->summary = opts.unescapeText ? summaryLine->value.unescape_ical() : summaryLine->value;
        }
        if (VLine_ptr locLine = obj->getPropertyByName("LOCATION")) {
            ev->location = opts.unescapeText ? locLine->value.unescape_ical() : locLine->value;
        }
        if (VLine_ptr statusLine = obj->getPropertyByName("STATUS")) {
            ev->cancelled = statusLine->value.equals_icase("CANCELLED");
        }
        if (VLine_ptr recIdLine = obj->getPropertyByName("RECURRENCE-ID")) {
            string recTzid = recIdLine->getParam("TZID");
            DateTime recDt;
            if (DateTime::parse(recIdLine->value, recTzid, tzmap, recDt, opts.ignoreUnknownTZID)) {
                recDt.ensureAware(ev->start);
                ev->recurrenceId = recDt;
            }
        }

        // RRULE (only allocate when actually present!)
        if (VLine_ptr rRuleLine = obj->getPropertyByName("RRULE")) {
            string rrErr;
            if (!RRule::parse(rRuleLine->value, ev->start, ev->rrule, opts.invalidDateMode, &rrErr)) {
                if (errorMsg) *errorMsg = rrErr;
                return false;
            }
        }

        // EXDATE (multiple lines and comma-separated values)
        auto exLines = obj->getPropertiesByName("EXDATE");
        if (!exLines.empty()) {
            parseDateListProperty(exLines, tzmap, ev->start, opts.ignoreUnknownTZID, ev->exdates);
            if (ev->rrule) {
                for (const auto& ex : ev->exdates) {
                    ev->rrule->exclude(ex);
                }
            }
        }

        // RDATE (multiple lines and comma-separated values)
        auto rdateLines = obj->getPropertiesByName("RDATE");
        if (!rdateLines.empty()) {
            parseDateListProperty(rdateLines, tzmap, ev->start, opts.ignoreUnknownTZID, ev->rdates);
            std::sort(ev->rdates.begin(), ev->rdates.end());
            ev->rdates.erase(std::unique(ev->rdates.begin(), ev->rdates.end()), ev->rdates.end());
        }

        out = ev;
        return true;
    }

    void VEvent::addExclude(const DateTime& ex) {
        DateTime dt = ex;
        dt.ensureAware(this->start);
        this->exdates.push_back(dt);
        if (this->rrule) {
            this->rrule->exclude(dt);
        }
    }

    void VEvent::str(ostream& out) const {
        out << "VEVENT: " << this->summary << uICAL::endl;
        out << " - start: " << this->start << uICAL::endl;
        out << " - end: " << this->end << uICAL::endl;
        if (this->rrule) {
            out << " - rrule: " << this->rrule << uICAL::endl;
        }
    }
}

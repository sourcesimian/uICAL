/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/util.h"
#include "uICAL/logging.h"
#include "uICAL/calendar.h"
#include "uICAL/calendarentry.h"
#include "uICAL/tzmap.h"
#include "uICAL/vevent.h"
#include "uICAL/veventiter.h"
#include "uICAL/vobject.h"
#include "uICAL/vobjectstream.h"
#include "uICAL/vline.h"
#include "uICAL/vlinestream.h"

namespace uICAL {
    namespace {
        VObjectStream::lineP_t makeCalendarLineFilter() {
            return [](const string& parent, const string& line) -> bool {
                if (parent == "VCALENDAR") {
                    return line.empty();
                }
                if (parent == "VTIMEZONE") {
                    return line.empty() || line == "TZID";
                }
                if (parent == "STANDARD" || parent == "DAYLIGHT") {
                    return line.empty() ||
                           line == "TZOFFSETFROM" ||
                           line == "TZOFFSETTO" ||
                           line == "TZNAME" ||
                           line == "DTSTART" ||
                           line == "RRULE";
                }
                if (parent == "VEVENT") {
                    return line.empty() ||
                           line == "UID" ||
                           line == "SUMMARY" ||
                           line == "LOCATION" ||
                           line == "DTSTART" ||
                           line == "DTEND" ||
                           line == "DURATION" ||
                           line == "RRULE" ||
                           line == "EXDATE" ||
                           line == "RDATE" ||
                           line == "STATUS" ||
                           line == "RECURRENCE-ID";
                }
                return false;
            };
        }

        // Stream VTIMEZONEs and VEVENTs through a callback without retaining VEvents
        Status streamCalendarObjects(
            istream& ical,
            TZMap_ptr& tzmap,
            const ParseOptions& opts,
            std::function<bool(const VEvent_ptr&)> onEvent) {

            if (!tzmap) {
                tzmap = new_ptr<TZMap>();
            }

            VLineStream lines(ical, opts.maxLineLength);
            VObjectStream stm(lines, makeCalendarLineFilter(), opts.maxComponentDepth);

            VObject_ptr root;
            Status st = stm.nextObject(false, root);
            if (!st.ok()) {
                return st;
            }
            if (!root || root->getName() != "VCALENDAR") {
                string got = root ? root->getName() : string("<none>");
                string msg = string("Parse error, expected VCALENDAR, got: ") + got;
                log_error("%s", msg.c_str());
                return Status::error(ErrorCode::PARSE_ERROR, msg);
            }

            for (;;) {
                VObject_ptr child;
                st = stm.nextObject(true, child);
                if (!st.ok()) {
                    if (ical.timedOut()) {
                        return Status::error(ErrorCode::STREAM_TIMEOUT, "Stream timed out before END:VCALENDAR");
                    }
                    return st;
                }
                if (!child) {
                    if (!stm.lastEndTag().empty() && stm.lastEndTag() != "VCALENDAR") {
                        return Status::error(ErrorCode::PARSE_ERROR,
                            string("Unexpected END:") + stm.lastEndTag() + " before END:VCALENDAR");
                    }
                    break;
                }

                if (child->getName() == "VTIMEZONE") {
                    tzmap->add(child);
                } else if (child->getName() == "VEVENT") {
                    VEvent_ptr ev;
                    string evErr;
                    if (!VEvent::parse(child, tzmap, ev, opts, &evErr)) {
                        log_warning("Skipping malformed VEVENT: %s", evErr.c_str());
                        if (!opts.skipMalformedEvents) {
                            return Status::error(ErrorCode::VALUE_ERROR, evErr);
                        }
                        continue;
                    }
                    if (!onEvent(ev)) {
                        return Status::OK();
                    }
                }

                if (opts.yieldCallback) {
                    opts.yieldCallback();
                }
            }

            if (opts.requireEndCalendar && !lines.sawEndCalendar()) {
                if (ical.timedOut()) {
                    return Status::error(ErrorCode::STREAM_TIMEOUT, "Calendar stream timed out before END:VCALENDAR");
                }
                return Status::error(ErrorCode::STREAM_TRUNCATED, "Calendar stream truncated before END:VCALENDAR");
            }

            return Status::OK();
        }
    }

    // -------------------------------------------------------------------------
    // Single-pass streaming: forEachOccurrence
    // -------------------------------------------------------------------------
    Status Calendar::forEachOccurrence(
        istream& ical,
        const DateTime& begin,
        const DateTime& end,
        occurrence_cb_t onOccurrence,
        const ParseOptions& opts,
        TZMap_ptr* outTzMap) {

        if (begin.valid() && end.valid() && end < begin) {
            return Status::error(ErrorCode::VALUE_ERROR, "Begin and end describe a negative range");
        }
        if (!onOccurrence) {
            return Status::OK();
        }

        TZMap_ptr tzmap = (outTzMap && *outTzMap) ? *outTzMap : new_ptr<TZMap>();

        Status st = streamCalendarObjects(ical, tzmap, opts, [&](const VEvent_ptr& ev) -> bool {
            if (opts.skipCancelledEvents && ev->cancelled) {
                return true;
            }
            VEventIter it(ev, begin, end, opts.maxRRuleIterations, opts.yieldCallback);
            while (it.next()) {
                if (!onOccurrence(it.entryValue())) {
                    return false;
                }
            }
            return true;
        });

        if (outTzMap) {
            *outTzMap = tzmap;
        }
        return st;
    }

    // -------------------------------------------------------------------------
    // Single-pass streaming: collectUpcoming (O(maxEvents) RAM + RECURRENCE-ID)
    // -------------------------------------------------------------------------
    Status Calendar::collectUpcoming(
        istream& ical,
        const DateTime& begin,
        const DateTime& end,
        size_t maxEvents,
        std::vector<CalendarEntry>& outEvents,
        const ParseOptions& opts,
        TZMap_ptr* outTzMap) {

        outEvents.clear();
        if (begin.valid() && end.valid() && end < begin) {
            return Status::error(ErrorCode::VALUE_ERROR, "Begin and end describe a negative range");
        }
        if (maxEvents == 0) {
            return Status::OK();
        }

        outEvents.reserve(maxEvents < 64 ? maxEvents : 64);
        TZMap_ptr tzmap = (outTzMap && *outTzMap) ? *outTzMap : new_ptr<TZMap>();

        // Track RECURRENCE-ID overrides whose original instance falls near the query window
        struct OverrideKey {
            string uid;
            seconds_t recEpoch;
        };
        std::vector<OverrideKey> overrides;

        auto isOverridden = [&](const string& uid, seconds_t startEpoch) -> bool {
            if (uid.empty()) return false;
            for (const auto& ov : overrides) {
                if (ov.recEpoch == startEpoch && ov.uid == uid) return true;
            }
            return false;
        };

        auto insertSorted = [&](const CalendarEntry& entry) {
            const seconds_t ep = entry.startEpoch();
            // Deduplicate identical (startEpoch, summary)
            for (const auto& existing : outEvents) {
                if (existing.startEpoch() == ep && existing.summary() == entry.summary()) {
                    return;
                }
            }

            size_t pos = outEvents.size();
            for (size_t i = 0; i < outEvents.size(); ++i) {
                if (ep < outEvents[i].startEpoch()) {
                    pos = i;
                    break;
                }
            }
            if (pos >= maxEvents) return;

            if (outEvents.size() < maxEvents) {
                outEvents.insert(outEvents.begin() + static_cast<std::ptrdiff_t>(pos), entry);
            } else {
                outEvents.pop_back();
                outEvents.insert(outEvents.begin() + static_cast<std::ptrdiff_t>(pos), entry);
            }
        };

        Status st = streamCalendarObjects(ical, tzmap, opts, [&](const VEvent_ptr& ev) -> bool {
            // Record RECURRENCE-ID override (even if cancelled, to suppress master occurrence!)
            if (opts.handleRecurrenceOverrides && ev->recurrenceId.valid() && !ev->uid.empty()) {
                seconds_t recEp = ev->recurrenceId.epochSeconds();
                bool nearWindow = (!begin.valid() || recEp >= begin.epochSeconds() - 7LL * 86400LL) &&
                                  (!end.valid() || recEp <= end.epochSeconds() + 7LL * 86400LL);
                if (nearWindow) {
                    overrides.push_back(OverrideKey{ev->uid, recEp});
                    // Remove any previously collected master occurrence matching this override
                    outEvents.erase(
                        std::remove_if(outEvents.begin(), outEvents.end(),
                            [&](const CalendarEntry& e) {
                                return e.startEpoch() == recEp && e.uid() == ev->uid;
                            }),
                        outEvents.end());
                }
            }

            if (opts.skipCancelledEvents && ev->cancelled) {
                return true;
            }

            VEventIter it(ev, begin, end, opts.maxRRuleIterations, opts.yieldCallback);
            while (it.next()) {
                CalendarEntry entry = it.entryValue();
                // Skip master occurrence if an override for (uid, startEpoch) was already seen
                if (opts.handleRecurrenceOverrides && !ev->recurrenceId.valid() &&
                    isOverridden(ev->uid, entry.startEpoch())) {
                    continue;
                }
                insertSorted(entry);
            }
            return true;
        });

        if (outTzMap) {
            *outTzMap = tzmap;
        }
        return st;
    }

    // -------------------------------------------------------------------------
    // In-memory Calendar::load
    // -------------------------------------------------------------------------
    Status Calendar::load(
        istream& ical,
        Calendar_ptr& outCal,
        TZMap_ptr& tzmap,
        const ParseOptions& opts,
        eventP_t addEvent) {

        outCal = nullptr;
        Calendar_ptr cal = new_ptr<Calendar>();

        // Collect RECURRENCE-ID overrides to exclude on their master UID events
        std::vector<std::pair<string, DateTime>> overrides;

        Status st = streamCalendarObjects(ical, tzmap, opts, [&](const VEvent_ptr& ev) -> bool {
            if (opts.handleRecurrenceOverrides && ev->recurrenceId.valid() && !ev->uid.empty()) {
                overrides.push_back(std::make_pair(ev->uid, ev->recurrenceId));
            }
            if (opts.skipCancelledEvents && ev->cancelled) {
                return true;
            }
            if (!addEvent || addEvent(*ev)) {
                cal->addEvent(ev);
            } else {
                log_debug("Event ignored: %s @ %s", ev->summary.c_str(), ev->start.as_str().c_str());
            }
            return true;
        });

        if (!st.ok()) {
            return st;
        }

        // Link RECURRENCE-ID overrides as exclusions on their master recurring VEVENTs
        if (opts.handleRecurrenceOverrides && !overrides.empty()) {
            for (const auto& ov : overrides) {
                for (const auto& ev : cal->events) {
                    if (!ev->recurrenceId.valid() && ev->uid == ov.first) {
                        ev->addExclude(ov.second);
                    }
                }
            }
        }

        outCal = cal;
        return Status::OK();
    }

    Calendar_ptr Calendar::load(istream& ical, const ParseOptions& opts) {
        TZMap_ptr tzmap = new_ptr<TZMap>();
        return Calendar::load(ical, tzmap, nullptr, opts);
    }

    Calendar_ptr Calendar::load(istream& ical, eventP_t addEvent, const ParseOptions& opts) {
        TZMap_ptr tzmap = new_ptr<TZMap>();
        return Calendar::load(ical, tzmap, std::move(addEvent), opts);
    }

    Calendar_ptr Calendar::load(istream& ical, TZMap_ptr& tzmap, const ParseOptions& opts) {
        return Calendar::load(ical, tzmap, nullptr, opts);
    }

    Calendar_ptr Calendar::load(istream& ical, TZMap_ptr& tzmap, eventP_t addEvent, const ParseOptions& opts) {
        Calendar_ptr cal;
        Status st = Calendar::load(ical, cal, tzmap, opts, std::move(addEvent));
        if (!st.ok()) {
            #if UICAL_EXCEPTIONS_ENABLED
                if (st.code == ErrorCode::VALUE_ERROR) throw ValueError(st.message);
                throw ParseError(st.message);
            #endif
            return nullptr;
        }
        return cal;
    }

    void Calendar::addEvent(const VEvent_ptr& event) {
        if (event) {
            this->events.push_back(event);
        }
    }

    void Calendar::str(ostream& out) const {
        out << "CALENDAR" << uICAL::endl;
    }
}

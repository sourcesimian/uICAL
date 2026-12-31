/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_calendar_h
#define uical_calendar_h

#include <cstddef>
#include <functional>
#include <vector>
#include "uICAL/base.h"
#include "uICAL/calendarentry.h"
#include "uICAL/datetime.h"

namespace uICAL {
    class Calendar : public Base {
        public:
            Calendar() = default;

            using eventP_t = std::function<bool (const VEvent&)>;
            // Return true to continue streaming, false to stop early
            using occurrence_cb_t = std::function<bool (const CalendarEntry&)>;

            // -----------------------------------------------------------------
            // Recommended Embedded / Low-Memory Streaming APIs (O(1) / O(k) RAM)
            // -----------------------------------------------------------------

            // Single-pass streaming: evaluates each VEVENT's occurrences in [begin, end]
            // as it arrives and immediately releases the event. Peak RAM is O(1) w.r.t.
            // total calendar size.
            static Status forEachOccurrence(
                istream& ical,
                const DateTime& begin,
                const DateTime& end,
                occurrence_cb_t onOccurrence,
                const ParseOptions& opts = ParseOptions(),
                TZMap_ptr* outTzMap = nullptr);

            // Single-pass streaming into a bounded, chronologically sorted, deduplicated
            // list of at most `maxEvents` upcoming occurrences in [begin, end].
            // Handles RECURRENCE-ID overrides cleanly in O(maxEvents) RAM.
            static Status collectUpcoming(
                istream& ical,
                const DateTime& begin,
                const DateTime& end,
                size_t maxEvents,
                std::vector<CalendarEntry>& outEvents,
                const ParseOptions& opts = ParseOptions(),
                TZMap_ptr* outTzMap = nullptr);

            // -----------------------------------------------------------------
            // In-Memory Calendar Loading APIs
            // -----------------------------------------------------------------

            // Non-throwing load API
            static Status load(
                istream& ical,
                Calendar_ptr& outCal,
                TZMap_ptr& tzmap,
                const ParseOptions& opts = ParseOptions::legacy(),
                eventP_t addEvent = nullptr);

            // Backwards-compatible convenience overloads (default to strict ParseOptions::legacy())
            static Calendar_ptr load(istream& ical, const ParseOptions& opts = ParseOptions::legacy());
            static Calendar_ptr load(istream& ical, eventP_t addEvent, const ParseOptions& opts = ParseOptions::legacy());
            static Calendar_ptr load(istream& ical, TZMap_ptr& tzmap, const ParseOptions& opts = ParseOptions::legacy());
            static Calendar_ptr load(istream& ical, TZMap_ptr& tzmap, eventP_t addEvent, const ParseOptions& opts = ParseOptions::legacy());

            void addEvent(const VEvent_ptr& event);
            size_t eventCount() const { return events.size(); }

            void str(ostream& out) const override;

            friend class CalendarIter;

        protected:
            using events_t = std::vector<VEvent_ptr>;
            events_t events;
    };
}
#endif

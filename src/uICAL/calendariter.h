/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_calendariter_h
#define uical_calendariter_h

#include <vector>
#include "uICAL/types.h"
#include "uICAL/datetime.h"

namespace uICAL {
    class CalendarIter {
        public:
            // Existing in-memory Calendar iterator API
            CalendarIter(const Calendar_ptr& cal,
                         const DateTime& begin,
                         const DateTime& end,
                         const ParseOptions& opts = ParseOptions());

            // Streaming extension behind the existing CalendarIter API:
            // Streams `ical` in a single pass keeping at most `maxEvents` occurrences
            // (or all occurrences in [begin, end] if maxEvents == 0) in O(k) RAM.
            // Errors are captured in status() rather than thrown.
            CalendarIter(istream& ical,
                         const DateTime& begin,
                         const DateTime& end,
                         size_t maxEvents = 0,
                         const ParseOptions& opts = ParseOptions(),
                         TZMap_ptr* outTzMap = nullptr);

            bool next();
            CalendarEntry_ptr current() const;

            // Non-throwing error inspection
            const Status& status() const { return this->error_; }
            bool ok() const { return this->error_.ok(); }

        protected:
            const Calendar_ptr cal;

            using events_t = std::vector<VEventIter_ptr>;
            events_t events;

            // Used when constructed directly from an istream (streaming mode)
            bool streamingMode;
            std::vector<CalendarEntry> streamedEntries;
            size_t streamedIndex;

            CalendarEntry_ptr currentEntry;
            Status error_;
    };
}
#endif

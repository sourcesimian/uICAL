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
#include "uICAL/calendariter.h"
#include "uICAL/vevent.h"
#include "uICAL/veventiter.h"

namespace uICAL {
    CalendarIter::CalendarIter(const Calendar_ptr& cal,
                               const DateTime& begin,
                               const DateTime& end,
                               const ParseOptions& opts)
    : cal(cal)
    {
        if (begin.valid() && end.valid() && end < begin) {
            log_error("Begin and end describe a negative range: %s -> %s",
                      begin.as_str().c_str(), end.as_str().c_str());
            #if UICAL_EXCEPTIONS_ENABLED
                throw ValueError("Begin and end describe a negative range");
            #else
                return;
            #endif
        }

        if (!this->cal) {
            return;
        }

        for (const auto& ev : this->cal->events) {
            VEventIter_ptr evIt = new_ptr<VEventIter>(
                ev, begin, end, opts.maxRRuleIterations, opts.yieldCallback);
            if (evIt->next()) {
                this->events.push_back(std::move(evIt));
            }
        }

        // Build min-heap using explicit comparator (VEventIterPtrGreater -> smallest at front)
        std::make_heap(this->events.begin(), this->events.end(), VEventIterPtrGreater{});
    }

    bool CalendarIter::next() {
        if (this->events.empty()) {
            this->currentEntry = nullptr;
            return false;
        }

        std::pop_heap(this->events.begin(), this->events.end(), VEventIterPtrGreater{});
        VEventIter_ptr minEv = std::move(this->events.back());
        this->events.pop_back();

        this->currentEntry = minEv->entry();

        if (minEv->next()) {
            this->events.push_back(std::move(minEv));
            std::push_heap(this->events.begin(), this->events.end(), VEventIterPtrGreater{});
        }
        return true;
    }

    CalendarEntry_ptr CalendarIter::current() const {
        if (!this->currentEntry) {
            log_warning("%s", "No more entries");
            #if UICAL_EXCEPTIONS_ENABLED
                throw RecurrenceError("No more entries");
            #endif
        }
        return this->currentEntry;
    }
}

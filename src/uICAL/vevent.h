/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_vevent_h
#define uical_vevent_h

#include <vector>
#include "uICAL/base.h"
#include "uICAL/datetime.h"

namespace uICAL {
    class VObject;

    class VEvent : public Base {
        public:
            VEvent() : cancelled(false) {}
            VEvent(const VObject_ptr& event,
                   const TZMap_ptr& tzmap,
                   const ParseOptions& opts = ParseOptions());

            static bool parse(const VObject_ptr& obj,
                              const TZMap_ptr& tzmap,
                              VEvent_ptr& out,
                              const ParseOptions& opts = ParseOptions(),
                              string* errorMsg = nullptr);

            void addExclude(const DateTime& ex);
            bool isRecurring() const { return rrule != nullptr || !rdates.empty(); }

            void str(ostream& out) const override;

            string uid;
            string summary;
            string location;
            DateTime start;
            DateTime end;
            DateTime recurrenceId;
            bool cancelled;

            // Nullable: nullptr for non-recurring events (saves ~380 bytes per event)
            RRule_ptr rrule;
            std::vector<DateTime> rdates;
            std::vector<DateTime> exdates;

            friend class VEventIter;
    };
}
#endif

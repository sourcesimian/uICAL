/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_calendarentry_h
#define uical_calendarentry_h

#include "uICAL/base.h"
#include "uICAL/datetime.h"
#include "uICAL/dateperiod.h"

namespace uICAL {
    class CalendarEntry : public Base {
        public:
            enum class Type {
                NONE, EVENT,
            };

            CalendarEntry();
            CalendarEntry(Type type, const string& summary, const DateTime& start);
            CalendarEntry(Type type, const string& summary, const DateTime& start, const DatePeriod& span);
            CalendarEntry(Type type,
                          const string& uid,
                          const string& summary,
                          const string& location,
                          const DateTime& start,
                          const DatePeriod& span);

            Type type() const;
            const string& uid() const;
            const string& summary() const;
            const string& location() const;
            DateTime start() const;
            DateTime end() const;
            DatePeriod span() const;
            seconds_t startEpoch() const;
            seconds_t endEpoch() const;
            bool isAllDay() const;

            void str(ostream& out) const override;

            static string asString(Type type);

        protected:
            Type _type;
            string _uid;
            string _summary;
            string _location;
            DateTime _start;
            DatePeriod _span;
    };
}

#endif

/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_rrule_h
#define uical_rrule_h

#include <utility>
#include <vector>
#include "uICAL/base.h"
#include "uICAL/datetime.h"

namespace uICAL {
    class DateStamp;

    class RRule : public Base {
        public:
            enum class Freq {
                NONE, SECONDLY, MINUTELY, HOURLY, DAILY, WEEKLY, MONTHLY, YEARLY,
            };

            using Day_pair = std::pair<int, DateTime::Day>;
            using Day_vector = std::vector<Day_pair>;

            RRule(const string& rrule,
                  const DateTime& dtstart,
                  InvalidDateMode invalidDateMode = InvalidDateMode::SKIP);

            static bool parse(const string& rrule,
                              const DateTime& dtstart,
                              RRule_ptr& out,
                              InvalidDateMode invalidDateMode = InvalidDateMode::SKIP,
                              string* errorMsg = nullptr);

            void exclude(const DateTime& exclude);
            bool excluded(const DateTime& now) const;

            void str(ostream& out) const override;

            friend class RRuleIter;
            friend class ByWeekDayCounter;

            const DateTime dtstart;
            InvalidDateMode invalidDateMode;

            Freq freq;
            int interval;
            int count;
            DateTime::Day wkst;
            DateTime until;
            std::vector<unsigned> bySecond;
            std::vector<unsigned> byMinute;
            std::vector<unsigned> byHour;
            std::vector<Day_pair> byDay;
            std::vector<int> byMonthDay;
            std::vector<unsigned> byMonth;
            std::vector<int> byYearDay;
            std::vector<unsigned> byWeekNo;
            std::vector<int> bySetPos;

            std::vector<DateTime> excludes;

        protected:
            struct PrivateTag {};
            RRule(PrivateTag, const DateTime& dtstart, InvalidDateMode mode);

            bool parseRRule(const string& rrule, string* errorMsg);
            bool parseByDay(const string& value, Day_vector& out, string* errorMsg) const;
            static bool parseDay(const string& value, DateTime::Day& out);
            bool parseDate(const string& value, DateTime& out) const;

            static const char* dayAsString(DateTime::Day day);
            static const char* frequencyAsString(Freq freq);
    };

    ostream& operator << (ostream& out, const RRule::Day_pair& dp);
}
#endif

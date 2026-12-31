/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_datestamp_h
#define uical_datestamp_h

#include "uICAL/base.h"
#include "uICAL/datetime.h"
#include "uICAL/epochtime.h"

namespace uICAL {
    class DateStamp : public Base {
        public:
            DateStamp();
            explicit DateStamp(const string& datestamp);
            DateStamp(int year, unsigned month, unsigned day,
                      unsigned hour, unsigned minute, unsigned second);

            static bool parse(const string& datestamp, DateStamp& out);

            void str(ostream& out) const override;

            int year;
            unsigned month;
            unsigned day;
            unsigned hour;
            unsigned minute;
            unsigned second;

            bool valid() const;

            DateTime::Day dayOfWeek() const;
            unsigned weekNo(DateTime::Day wkst = DateTime::Day::MON) const;
            unsigned dayOfYear() const;
            unsigned daysInMonth() const;
            unsigned daysInYear() const;

            void incYear(unsigned n);
            void incMonth(unsigned n);
            void incWeek(unsigned n, DateTime::Day wkst);
            void incDay(unsigned n);
            void incHour(unsigned n);
            void incMinute(unsigned n);
            void incSecond(unsigned n);

            void decDay(unsigned n);
            void decMonth(unsigned n);

            void setWeekNo(unsigned n, DateTime::Day wkst = DateTime::Day::MON);

            DateStamp(const DateStamp&) = default;
            DateStamp& operator = (const DateStamp& ds) = default;

            bool operator > (const DateStamp& ds) const;
            bool operator >= (const DateStamp& ds) const;
            bool operator < (const DateStamp& ds) const;
            bool operator <= (const DateStamp& ds) const;
            bool operator == (const DateStamp& ds) const;
            bool operator != (const DateStamp& ds) const;

        protected:
            void validate() const;
            static DateTime::Day getWeekDay(int64_t days);
    };
}
#endif

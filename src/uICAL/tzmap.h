/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_tzinfo_h
#define uical_tzinfo_h

#include <map>
#include <vector>
#include "uICAL/base.h"
#include "uICAL/types.h"

namespace uICAL {
    class TZMap : public Base {
        public:
            struct Observance {
                int offsetFrom = 0;      // minutes from UTC before transition
                int offsetTo = 0;        // minutes from UTC after transition (active offset)
                string name;             // TZNAME (fallback to offset string)
                int startYear = 1970;
                unsigned startMonth = 1;
                unsigned startDay = 1;
                unsigned startHour = 0;
                unsigned startMinute = 0;
                unsigned startSecond = 0;

                // Simplified yearly transition rule (covers standard VTIMEZONE RRULEs)
                bool hasRRule = false;
                unsigned ruleMonth = 0;  // 1..12 (0 = use startMonth)
                int ruleByDayNth = 0;    // e.g. 1 (1st), 2 (2nd), -1 (last), 0 = use monthDay
                unsigned ruleByDayDow = 0; // 1=MON .. 7=SUN
                int ruleByMonthDay = 0;  // 1..31 or negative
            };

            struct Entry {
                string id;
                bool hasStandard = false;
                Observance standard;
                bool hasDaylight = false;
                Observance daylight;
            };

            TZMap();

            void add(const VObject_ptr& timezone);
            void add(const string& id, const string& name, const string& tz);
            // Non-throwing overload returning false and populating outStatus on invalid offset
            bool add(const string& id, const string& name, const string& tz, Status* outStatus);

            bool hasId(const string& tzId) const;
            string findId(const string& nameOrId) const;

            // Standard offset (minutes) and name
            int getOffset(const string& tzId) const;
            string getName(const string& tzId) const;

            // DST-aware conversions & offset/name queries for a given timestamp
            seconds_t localToUTC(const string& tzId, seconds_t localSeconds) const;
            seconds_t utcToLocal(const string& tzId, seconds_t utcSeconds) const;
            int getOffsetAtUTC(const string& tzId, seconds_t utcSeconds) const;
            string getNameAtUTC(const string& tzId, seconds_t utcSeconds) const;

            void str(ostream& out) const override;

        protected:
            static bool parseObservance(const VObject_ptr& comp, Observance& out);
            static seconds_t transitionLocalSeconds(const Observance& obs, int year);
            static bool isDaylightAtUTC(const Entry& entry, seconds_t utcSeconds);
            static bool isDaylightAtLocal(const Entry& entry, seconds_t localSeconds);

            std::map<string, Entry> entries;
    };
}
#endif

/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_tz_h
#define uical_tz_h

#include "uICAL/base.h"
#include "uICAL/types.h"

namespace uICAL {
    class DateStamp;
    class TZMap;

    class TZ : public Base {
        public:
            static TZ_ptr undef();
            static TZ_ptr unaware();
            static TZ_ptr utc();

            TZ();
            explicit TZ(int offsetMins);
            explicit TZ(const string& tz);
            TZ(const string& tz, const TZMap_ptr& tzmap);

            // Non-throwing parser for timezone offset strings ("Z", "+HHMM", "-HHMM", etc.)
            static bool parse(const string& tz, TZ& out);

            seconds_t toUTC(seconds_t localTimestamp) const;
            seconds_t fromUTC(seconds_t utcTimestamp) const;

            bool is_defined() const;
            bool is_aware() const;
            int offset() const;
            int offsetAtUTC(seconds_t utcTimestamp) const;
            string nameAtUTC(seconds_t utcTimestamp) const;

            void str(ostream& out) const override;

            static bool parseOffset(const string& offset, int& offsetMinsOut);
            static int parseOffset(const string& offset);
            static void offsetAsString(ostream& out, int offsetMins);

        protected:
            bool defined;
            bool aware;

        private:
            int offsetMins;
            TZMap_ptr idmap;
            string id;
    };
}
#endif

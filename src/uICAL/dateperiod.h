/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_datespan_h
#define uical_datespan_h

#include "uICAL/base.h"
#include "uICAL/types.h"

namespace uICAL {
    class DatePeriod : public Base {
        public:
            DatePeriod();
            explicit DatePeriod(seconds_t span);

            // Parse RFC 5545 DURATION value: [+|-]P(nW | [nD][T[nH][nM][nS]])
            static bool parse(const string& dur, DatePeriod& out);

            seconds_t totalSeconds() const;

            void str(ostream& out) const override;

        protected:
            seconds_t spanSeconds;
    };
}

#endif

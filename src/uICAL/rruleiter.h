/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_rruleiter_h
#define uical_rruleiter_h

#include <cstdint>
#include <functional>
#include "uICAL/base.h"
#include "uICAL/datetime.h"

namespace uICAL {
    class Counter;
    class RRule;

    class RRuleIter : public Base {
        public:
            RRuleIter(const RRule_ptr& rr,
                      const DateTime& begin,
                      const DateTime& end,
                      uint32_t maxIterations = 10000,
                      std::function<void()> yieldCallback = nullptr);

            bool next();
            DateTime now() const;
            // Non-throwing alternative to now(): populates `out` and returns true if valid
            bool current(DateTime& out) const;

            // Non-throwing error inspection
            const Status& status() const { return this->error_; }
            bool ok() const { return this->error_.ok(); }

            void str(ostream& out) const override;

        protected:
            bool start();
            bool expired(const DateTime& current) const;
            bool nextExclude();
            bool nextNow();
            void setCurrentNow();
            bool setupCounters(const DateStamp& base);

            const RRule_ptr rr;

            DateTime range_begin;
            DateTime range_end;

            Cascade_ptr cascade;
            int count;
            bool started;
            bool exhausted;
            uint32_t maxIterations;
            std::function<void()> yieldCallback;

            DateTime current_now;
            Status error_;
    };
}
#endif

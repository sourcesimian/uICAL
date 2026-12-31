/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_cascade_h
#define uical_cascade_h

#include <functional>
#include <vector>
#include "uICAL/types.h"
#include "uICAL/counter.h"

namespace uICAL {
    class Cascade : public Counter {
        public:
            using counters_t = std::vector<Counter_ptr>;
            using sync_f = std::function<void(counters_t::iterator it)>;

            Cascade() = default;
            virtual ~Cascade() = default;

            bool reset(const DateStamp& base) override;
            bool next() override;
            DateStamp value() const override;

            bool syncLock(const DateStamp& from, const DateStamp& now) const override;
            const string name() const override;

            void str(ostream& out) const override;

            void add(Counter_ptr counter);
            void add(const std::vector<Counter_ptr>& counters);
            size_t size() const;

            bool resetCascade(counters_t::iterator it, sync_f sync);
            bool initCounters(const DateStamp& base, const DateStamp& from,
                              const DateStamp& fastForwardTarget = DateStamp());

        protected:
            void wrap() override {}

            counters_t counters;
    };
}
#endif

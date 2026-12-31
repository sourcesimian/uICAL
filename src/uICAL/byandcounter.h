/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_bycounterset_h
#define uical_bycounterset_h

#include <vector>
#include "uICAL/counter.h"

namespace uICAL {
    class ByAndCounter : public Counter {
        public:
            static Counter_ptr init(const std::vector<Counter_ptr>& counters);

            explicit ByAndCounter(const std::vector<Counter_ptr>& counters);
            virtual ~ByAndCounter() = default;

            bool next() override;
            bool reset(const DateStamp& base) override;
            DateStamp value() const override;
            void str(ostream& out) const override;
            bool syncLock(const DateStamp& from, const DateStamp& now) const override;

        protected:
            const string name() const override { return "ByAndCounter"; }
            void wrap() override;

            bool findNextCommon();

            std::vector<Counter_ptr> counters;
            Counter_ptr current;
    };
}
#endif

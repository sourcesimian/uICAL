/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_bysetpos_h
#define uical_bysetpos_h

#include <vector>
#include "uICAL/counter.h"

namespace uICAL {
    class DateStamp;

    class BySetPosCounter : public CounterT<int> {
        public:
            static Counter_ptr init(Counter_ptr counter, const values_t& values);

            BySetPosCounter(Counter_ptr counter, const values_t& values);
            virtual ~BySetPosCounter() = default;

            bool reset(const DateStamp& base) override;
            bool next() override;
            DateStamp value() const override;

            bool syncLock(const DateStamp& from, const DateStamp& now) const override;
            const string name() const override { return "BySetPos"; }

            void str(ostream& out) const override;

        protected:
            Counter_ptr counter;
            std::vector<DateStamp> selected;
            size_t selectedIdx;
    };
}
#endif

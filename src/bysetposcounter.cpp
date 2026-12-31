/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/util.h"
#include "uICAL/bysetposcounter.h"

namespace uICAL {
    Counter_ptr BySetPosCounter::init(Counter_ptr counter, const values_t& values) {
        if (!values.empty() && counter) {
            return std::make_shared<BySetPosCounter>(std::move(counter), values);
        }
        return counter;
    }

    BySetPosCounter::BySetPosCounter(Counter_ptr counter, const values_t& values)
    : CounterT(values)
    , counter(std::move(counter))
    , selectedIdx(0)
    {}

    bool BySetPosCounter::reset(const DateStamp& base) {
        this->selected.clear();
        this->selectedIdx = 0;

        if (!this->counter || !this->counter->reset(base)) {
            return false;
        }

        std::vector<DateStamp> results;
        do {
            results.push_back(this->counter->value());
        } while (this->counter->next());

        const int total = static_cast<int>(results.size());
        if (total == 0) {
            return false;
        }

        // Safely resolve and bounds-check every BYSETPOS index per RFC 5545 §3.3.10
        for (int pos : this->values) {
            int idx = (pos > 0) ? (pos - 1) : (total + pos);
            if (idx >= 0 && idx < total) {
                this->selected.push_back(results[static_cast<size_t>(idx)]);
            }
        }

        if (this->selected.empty()) {
            return false;
        }

        std::sort(this->selected.begin(), this->selected.end());
        this->selected.erase(
            std::unique(this->selected.begin(), this->selected.end()),
            this->selected.end());
        return true;
    }

    bool BySetPosCounter::next() {
        ++this->selectedIdx;
        if (this->selectedIdx >= this->selected.size()) {
            this->selectedIdx = 0;
            return false;
        }
        return true;
    }

    DateStamp BySetPosCounter::value() const {
        if (this->selectedIdx < this->selected.size()) {
            return this->selected[this->selectedIdx];
        }
        return DateStamp();
    }

    bool BySetPosCounter::syncLock(const DateStamp& from, const DateStamp& now) const {
        return this->counter ? this->counter->syncLock(from, now) : true;
    }

    void BySetPosCounter::str(ostream& out) const {
        if (this->counter) this->counter->str(out);
        out << "[" << this->values << "]";
    }
}

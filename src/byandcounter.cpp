/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/util.h"
#include "uICAL/byandcounter.h"

namespace uICAL {
    Counter_ptr ByAndCounter::init(const std::vector<Counter_ptr>& counters) {
        if (counters.empty()) {
            return nullptr;
        }
        if (counters.size() == 1) {
            return counters.front();
        }
        return std::make_shared<ByAndCounter>(counters);
    }

    ByAndCounter::ByAndCounter(const std::vector<Counter_ptr>& counters)
    : counters(counters)
    , current(nullptr)
    {}

    void ByAndCounter::wrap() {
        this->current = nullptr;
    }

    bool ByAndCounter::syncLock(const DateStamp& from, const DateStamp& now) const {
        for (const auto& counter : this->counters) {
            if (!counter->syncLock(from, now)) return false;
        }
        return true;
    }

    bool ByAndCounter::reset(const DateStamp& base) {
        this->current = nullptr;
        if (this->counters.empty()) return false;
        for (const auto& counter : this->counters) {
            if (!counter->reset(base)) {
                return false;
            }
        }
        return this->findNextCommon();
    }

    bool ByAndCounter::next() {
        return this->findNextCommon();
    }

    bool ByAndCounter::findNextCommon() {
        if (this->counters.empty()) return false;
        if (this->current != nullptr) {
            if (!this->current->next()) {
                this->wrap();
                return false;
            }
        }
        for (;;) {
            auto minIt = std::min_element(this->counters.begin(), this->counters.end(), CounterPtrLess{});
            const Counter_ptr& minCounter = *minIt;
            DateStamp minVal = minCounter->value();
            bool notEqual = false;
            for (const auto& counter : this->counters) {
                if (minVal != counter->value()) {
                    notEqual = true;
                    break;
                }
            }
            if (notEqual) {
                if (!minCounter->next()) {
                    this->wrap();
                    return false;
                }
                continue;
            }
            this->current = minCounter;
            return true;
        }
    }

    DateStamp ByAndCounter::value() const {
        if (!this->current) {
            return DateStamp();
        }
        return this->current->value();
    }

    void ByAndCounter::str(ostream& out) const {
        Joiner values('&');
        for (const auto& counter : this->counters) {
            counter->str(values.out());
            values.next();
        }
        out << "(";
        values.str(out);
        out << ")";
    }
}

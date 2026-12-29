/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/util.h"
#include "uICAL/error.h"
#include "uICAL/counter.h"
#include "uICAL/logging.h"
#include "uICAL/cascade.h"

namespace uICAL {
    void Cascade::add(Counter_ptr counter) {
        if (counter) {
            this->counters.push_back(std::move(counter));
        }
    }

    void Cascade::add(const std::vector<Counter_ptr>& list) {
        for (const Counter_ptr& counter : list) {
            if (counter) {
                this->counters.push_back(counter);
            }
        }
    }

    size_t Cascade::size() const {
        return this->counters.size();
    }

    bool Cascade::reset(const DateStamp& base) {
        return this->initCounters(base, base);
    }

    DateStamp Cascade::value() const {
        if (this->counters.empty()) {
            return DateStamp();
        }
        return this->counters.front()->value();
    }

    bool Cascade::syncLock(const DateStamp& from, const DateStamp& now) const {
        (void)from;
        (void)now;
        return true;
    }

    const string Cascade::name() const {
        Joiner names(',');
        for (const auto& counter : this->counters) {
            counter->str(names.out());
            names.next();
        }
        ostream out;
        names.str(out);
        return out.str();
    }

    bool Cascade::initCounters(const DateStamp& base, const DateStamp& begin,
                               const DateStamp& fastForwardTarget) {
        if (this->counters.empty()) {
            return false;
        }

        auto top = this->counters.end() - 1;
        if (!(*top)->reset(base)) {
            return false;
        }

        // O(1) fast-forward of top-level counter when COUNT is not set and target > base
        if (fastForwardTarget.valid() && fastForwardTarget > base) {
            (*top)->advanceTo(fastForwardTarget);
            if (!this->resetCascade(top, nullptr)) {
                return false;
            }
            // Ensure value >= base (fastForwardTarget >= base, but intra-period BY* might sit before base)
            const int maxFixup = 1000;
            for (int i = 0; i < maxFixup && this->value() < base; ++i) {
                if (!this->next()) return false;
            }
            return this->value() >= base;
        }

        bool spanExhausted = false;
        bool result = this->resetCascade(top, [&](counters_t::iterator it) {
            while (!(*it)->syncLock(begin, (*it)->value())) {
                if (!(*it)->next()) {
                    spanExhausted = true;
                    return;
                }
            }
        });

        if (!result) {
            return false;
        }

        if (spanExhausted || this->value() < begin) {
            const int maxIterations = 1000;
            for (int i = 0; i < maxIterations; ++i) {
                if (begin <= this->value()) {
                    return true;
                }
                if (!this->next()) {
                    return false;
                }
            }
            return begin <= this->value();
        }

        return true;
    }

    bool Cascade::resetCascade(counters_t::iterator it, sync_f sync) {
        if (this->counters.empty()) {
            return false;
        }

        // Safety limit prevents infinite loops on impossible rules (e.g. Feb 31 in SKIP mode)
        constexpr int kMaxResetRetries = 1000;
        int retries = 0;

        DateStamp base = (*it)->value();
        while (it != this->counters.begin()) {
            --it;
            if (!(*it)->reset(base)) {
                if (++retries > kMaxResetRetries) {
                    return false;
                }
                // Climb up the cascade until an ancestor counter can advance
                bool advanced = false;
                while (++it != this->counters.end()) {
                    if ((*it)->next()) {
                        advanced = true;
                        break;
                    }
                }
                if (!advanced) {
                    return false;
                }
                base = (*it)->value();
                // Once we advance past the initial period, syncLock is no longer needed
                sync = nullptr;
                continue;
            }

            if (sync != nullptr) {
                sync(it);
            }

            base = (*it)->value();
        }
        return true;
    }

    bool Cascade::next() {
        if (this->counters.empty()) {
            return false;
        }

        auto it = this->counters.begin();
        if (!(*it)->next()) {
            for (;;) {
                ++it;
                if (it == this->counters.end()) {
                    --it;
                    if (it == this->counters.begin()) {
                        return true;
                    }
                    break;
                }
                if ((*it)->next()) {
                    break;
                }
            }
            if (!this->resetCascade(it, nullptr)) {
                return false;
            }
        }
        return true;
    }

    void Cascade::str(ostream& out) const {
        Joiner names('+');
        for (const auto& counter : this->counters) {
            counter->str(names.out());
            names.next();
        }
        names.str(out);
    }
}

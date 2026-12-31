/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/util.h"
#include "uICAL/calendarentry.h"
#include "uICAL/datetime.h"
#include "uICAL/rruleiter.h"
#include "uICAL/vevent.h"
#include "uICAL/veventiter.h"

namespace uICAL {
    VEventIter::VEventIter(const VEvent_ptr& ice,
                           const DateTime& begin,
                           const DateTime& end,
                           uint32_t maxIterations,
                           std::function<void()> yieldCallback)
    : ice(ice)
    , range_begin(begin)
    , range_end(end)
    , span(ice ? (ice->end - ice->start) : DatePeriod(0))
    , singleMode(ice != nullptr && ice->rrule == nullptr)
    , singleConsumed(false)
    , hasRRuleVal(false)
    , rdateIdx(0)
    , hasRDateVal(false)
    , hasCurrent(false)
    {
        if (!this->ice) {
            this->singleMode = true;
            this->singleConsumed = true;
            return;
        }
        if (this->span.totalSeconds() < 0) {
            this->span = DatePeriod(0);
        }

        if (this->ice->rrule) {
            // Pass (range_begin - span) into RRuleIter so expired rules are rejected in O(1),
            // historical recurrences fast-forward in O(1), and in-progress events are kept.
            DateTime seekBegin;
            if (this->range_begin.valid()) {
                seekBegin = this->range_begin - this->span;
            }
            this->rrule = new_ptr<RRuleIter>(
                this->ice->rrule, seekBegin, this->range_end, maxIterations, std::move(yieldCallback));
            this->advanceRRule();
        }

        if (!this->ice->rdates.empty()) {
            this->advanceRDate();
        }
    }

    bool VEventIter::isExcluded(const DateTime& dt) const {
        for (const auto& ex : this->ice->exdates) {
            if (ex == dt) return true;
        }
        return false;
    }

    bool VEventIter::inWindow(const DateTime& occStart) const {
        if (this->range_end.valid() && occStart > this->range_end) {
            return false;
        }
        if (this->range_begin.valid()) {
            DateTime occEnd = occStart + this->span;
            if (this->span.totalSeconds() > 0) {
                if (occEnd <= this->range_begin) return false;
            } else {
                if (occStart < this->range_begin) return false;
            }
        }
        return true;
    }

    void VEventIter::advanceRRule() {
        this->hasRRuleVal = false;
        if (!this->rrule) return;
        while (this->rrule->next()) {
            DateTime candidate = this->rrule->now();
            if (!this->inWindow(candidate)) {
                continue;
            }
            this->rruleVal = candidate;
            this->hasRRuleVal = true;
            return;
        }
    }

    void VEventIter::advanceRDate() {
        this->hasRDateVal = false;
        while (this->rdateIdx < this->ice->rdates.size()) {
            DateTime candidate = this->ice->rdates[this->rdateIdx++];
            if (this->isExcluded(candidate)) continue;
            if (!this->inWindow(candidate)) continue;
            this->rdateVal = candidate;
            this->hasRDateVal = true;
            return;
        }
    }

    bool VEventIter::next() {
        // Fast path: non-recurring event (zero RRuleIter / Cascade overhead!)
        if (this->singleMode && !this->hasRDateVal) {
            if (this->singleConsumed) {
                this->hasCurrent = false;
                return false;
            }
            this->singleConsumed = true;
            if (!this->isExcluded(this->ice->start) && this->inWindow(this->ice->start)) {
                this->currentVal = this->ice->start;
                this->hasCurrent = true;
                return true;
            }
            this->hasCurrent = false;
            return false;
        }

        // Single start + RDATEs (no RRULE)
        if (this->singleMode) {
            bool hasSingle = !this->singleConsumed &&
                             !this->isExcluded(this->ice->start) &&
                             this->inWindow(this->ice->start);
            if (!hasSingle && !this->singleConsumed) {
                this->singleConsumed = true;
            }

            if (hasSingle && (!this->hasRDateVal || this->ice->start <= this->rdateVal)) {
                this->currentVal = this->ice->start;
                this->singleConsumed = true;
                if (this->hasRDateVal && this->rdateVal == this->currentVal) {
                    this->advanceRDate();
                }
                this->hasCurrent = true;
                return true;
            }
            if (this->hasRDateVal) {
                this->currentVal = this->rdateVal;
                this->advanceRDate();
                this->hasCurrent = true;
                return true;
            }
            this->hasCurrent = false;
            return false;
        }

        // Merge RRULE and RDATE streams in chronological order without duplicates
        if (!this->hasRRuleVal && !this->hasRDateVal) {
            this->hasCurrent = false;
            return false;
        }

        if (this->hasRRuleVal && (!this->hasRDateVal || this->rruleVal <= this->rdateVal)) {
            this->currentVal = this->rruleVal;
            bool dupRDate = (this->hasRDateVal && this->rdateVal == this->currentVal);
            this->advanceRRule();
            if (dupRDate) {
                this->advanceRDate();
            }
            this->hasCurrent = true;
            return true;
        }

        this->currentVal = this->rdateVal;
        this->advanceRDate();
        this->hasCurrent = true;
        return true;
    }

    DateTime VEventIter::now() const {
        return this->currentVal;
    }

    CalendarEntry VEventIter::entryValue() const {
        return CalendarEntry(
            CalendarEntry::Type::EVENT,
            this->ice->uid,
            this->ice->summary,
            this->ice->location,
            this->currentVal,
            this->span
        );
    }

    CalendarEntry_ptr VEventIter::entry() const {
        return new_ptr<CalendarEntry>(
            CalendarEntry::Type::EVENT,
            this->ice->uid,
            this->ice->summary,
            this->ice->location,
            this->currentVal,
            this->span
        );
    }
}

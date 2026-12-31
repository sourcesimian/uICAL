/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/util.h"
#include "uICAL/error.h"
#include "uICAL/logging.h"
#include "uICAL/rrule.h"
#include "uICAL/rruleiter.h"
#include "uICAL/counter.h"
#include "uICAL/bysetposcounter.h"
#include "uICAL/byweekdaycounter.h"
#include "uICAL/byandcounter.h"
#include "uICAL/cascade.h"

namespace uICAL {
    RRuleIter::RRuleIter(const RRule_ptr& rr,
                         const DateTime& begin,
                         const DateTime& end,
                         uint32_t maxIterations,
                         std::function<void()> yieldCallback)
    : rr(rr)
    , cascade(new_ptr<Cascade>())
    , count(0)
    , started(false)
    , exhausted(false)
    , maxIterations(maxIterations > 0 ? maxIterations : 10000u)
    , yieldCallback(std::move(yieldCallback))
    {
        if (begin.valid() && end.valid() && begin > end) {
            this->error_ = Status::error(ErrorCode::VALUE_ERROR, "Begin and end describe a negative range");
            this->exhausted = true;
            #if UICAL_EXCEPTIONS_ENABLED
                throw ValueError("Begin and end describe a negative range");
            #else
                return;
            #endif
        }

        if (!this->rr) {
            this->exhausted = true;
            return;
        }

        if (begin.valid()) {
            this->range_begin = begin;
            this->range_begin.ensureAware(rr->dtstart);
        }
        if (end.valid()) {
            this->range_end = end;
            this->range_end.ensureAware(rr->dtstart);
        }
    }

    bool RRuleIter::start() {
        this->started = true;

        if (this->exhausted || !this->rr || this->rr->count == 0) {
            this->exhausted = true;
            return false;
        }

        if (this->range_end.valid() && this->rr->dtstart > this->range_end) {
            this->exhausted = true;
            return false;
        }

        if (this->range_begin.valid() && this->rr->until.valid() && this->rr->until < this->range_begin) {
            this->exhausted = true;
            return false;
        }

        DateStamp base = this->rr->dtstart.datestamp();
        if (!this->setupCounters(base) || this->cascade->size() == 0) {
            this->exhausted = true;
            return false;
        }

        // O(1) fast-forward when COUNT is not set and range_begin > dtstart
        DateStamp fastTarget;
        if (this->range_begin.valid() && this->rr->count < 0 && this->range_begin > this->rr->dtstart) {
            fastTarget = this->range_begin.datestamp(this->rr->dtstart.tz);
        }

        if (!this->cascade->initCounters(base, base, fastTarget)) {
            this->exhausted = true;
            return false;
        }

        this->count = this->rr->count;
        this->setCurrentNow();

        // Check expiration on the very first generated occurrence
        if (this->expired(this->current_now)) {
            this->count = 0;
            this->exhausted = true;
            return false;
        }

        // Handle EXDATE matching the very first occurrence
        uint32_t steps = 0;
        while (this->rr->excluded(this->current_now)) {
            if (++steps > this->maxIterations) {
                this->exhausted = true;
                return false;
            }
            if (this->count > 0) {
                --this->count;
                if (this->count == 0) {
                    this->exhausted = true;
                    return false;
                }
            }
            if (!this->nextNow()) {
                this->exhausted = true;
                return false;
            }
            if (this->expired(this->current_now)) {
                this->count = 0;
                this->exhausted = true;
                return false;
            }
        }

        // Advance past range_begin if needed
        if (this->range_begin.valid()) {
            while (this->current_now < this->range_begin) {
                if (++steps > this->maxIterations) {
                    log_warning("RRuleIter reached maxIterations (%u) while seeking", this->maxIterations);
                    this->exhausted = true;
                    return false;
                }
                if (this->yieldCallback && (steps & 0x3Fu) == 0u) {
                    this->yieldCallback();
                }
                if (!this->next()) {
                    return false;
                }
            }
        }

        return true;
    }

    bool RRuleIter::current(DateTime& out) const {
        if (!this->started || this->exhausted || this->count == 0 || !this->current_now.valid()) {
            out = DateTime();
            return false;
        }
        out = this->current_now;
        return true;
    }

    DateTime RRuleIter::now() const {
        if (!this->started) {
            #if UICAL_EXCEPTIONS_ENABLED
                throw RecurrenceError("Not yet initialised, call next() first");
            #else
                return DateTime();
            #endif
        }
        if (this->exhausted || this->count == 0) {
            #if UICAL_EXCEPTIONS_ENABLED
                throw RecurrenceError("No more occurrences");
            #else
                return DateTime();
            #endif
        }
        if (!this->current_now.valid()) {
            #if UICAL_EXCEPTIONS_ENABLED
                throw ImplementationError("Now is invalid");
            #else
                return DateTime();
            #endif
        }
        return this->current_now;
    }

    bool RRuleIter::next() {
        if (!this->started) {
            return this->start();
        }
        if (this->exhausted) {
            return false;
        }

        if (this->count > 0) {
            --this->count;
        }
        if (this->count == 0) {
            this->exhausted = true;
            return false;
        }

        uint32_t steps = 0;
        for (;;) {
            if (++steps > this->maxIterations) {
                this->exhausted = true;
                return false;
            }
            if (!this->nextExclude()) {
                this->exhausted = true;
                return false;
            }
            if (this->current_now.valid()) {
                break;
            }
        }

        if (this->expired(this->current_now)) {
            this->count = 0;
            this->exhausted = true;
            return false;
        }

        return true;
    }

    bool RRuleIter::expired(const DateTime& current) const {
        if (this->rr->until.valid() && current > this->rr->until) {
            return true;
        }
        if (this->range_end.valid() && current > this->range_end) {
            return true;
        }
        return false;
    }

    bool RRuleIter::nextExclude() {
        if (!this->nextNow()) {
            return false;
        }

        if (!this->rr->excludes.empty()) {
            uint32_t steps = 0;
            for (;;) {
                if (!this->rr->excluded(this->current_now)) {
                    break;
                }
                if (++steps > this->maxIterations) {
                    return false;
                }
                if (this->count > 0) {
                    --this->count;
                }
                if (this->count == 0) {
                    return false;
                }
                if (!this->nextNow()) {
                    return false;
                }
            }
        }
        return true;
    }

    bool RRuleIter::nextNow() {
        if (!this->cascade->next()) {
            return false;
        }
        this->setCurrentNow();
        return true;
    }

    void RRuleIter::setCurrentNow() {
        DateStamp ds = this->cascade->value();
        this->current_now = DateTime(ds, this->rr->dtstart.tz, this->rr->dtstart.isDateOnly());
    }

    bool RRuleIter::setupCounters(const DateStamp& base) {
        const InvalidDateMode mode = this->rr->invalidDateMode;

        if (this->rr->freq == RRule::Freq::SECONDLY ||
            this->rr->freq == RRule::Freq::MINUTELY ||
            this->rr->freq == RRule::Freq::HOURLY) {
            if (!this->rr->byWeekNo.empty()) {
                this->error_ = Status::error(ErrorCode::ICAL_ERROR, "BYWEEKNO is N/A");
                log_error("%s", this->error_.message.c_str());
                return false;
            }

            if (!this->rr->bySecond.empty()) this->cascade->add(BySecondCounter::init(this->rr->bySecond));
            else if (this->rr->freq == RRule::Freq::SECONDLY)
                this->cascade->add(SecondInc::init(static_cast<unsigned>(this->rr->interval)));

            if (!this->rr->byMinute.empty()) this->cascade->add(ByMinuteCounter::init(this->rr->byMinute));
            else if (this->rr->freq == RRule::Freq::MINUTELY)
                this->cascade->add(MinuteInc::init(static_cast<unsigned>(this->rr->interval)));

            if (!this->rr->byHour.empty()) this->cascade->add(ByHourCounter::init(this->rr->byHour));
            else if (this->rr->freq == RRule::Freq::HOURLY)
                this->cascade->add(HourInc::init(static_cast<unsigned>(this->rr->interval)));

            std::vector<Counter_ptr> andCounters;
            if (!this->rr->byDay.empty())      andCounters.push_back(ByWeekDayCounter::init(this->rr->byDay, this->rr));
            if (!this->rr->byMonthDay.empty()) andCounters.push_back(ByMonthDayCounter::init(this->rr->byMonthDay, mode));
            if (!this->rr->byYearDay.empty())  andCounters.push_back(ByYearDayCounter::init(this->rr->byYearDay, mode));
            if (!andCounters.empty())          this->cascade->add(ByAndCounter::init(andCounters));

            if (!this->rr->byMonth.empty()) {
                this->cascade->add(ByMonthCounter::init(this->rr->byMonth));
                this->cascade->add(YearInc::init(1));
            }
            return true;
        }

        if (this->rr->freq == RRule::Freq::DAILY) {
            if (!this->rr->byWeekNo.empty()) {
                this->error_ = Status::error(ErrorCode::ICAL_ERROR, "BYWEEKNO is N/A");
                log_error("%s", this->error_.message.c_str());
                return false;
            }
            if (!this->rr->byYearDay.empty()) {
                this->error_ = Status::error(ErrorCode::ICAL_ERROR, "BYYEARDAY is N/A");
                log_error("%s", this->error_.message.c_str());
                return false;
            }

            if (!this->rr->bySecond.empty()) this->cascade->add(BySecondCounter::init(this->rr->bySecond));
            if (!this->rr->byMinute.empty()) this->cascade->add(ByMinuteCounter::init(this->rr->byMinute));
            if (!this->rr->byHour.empty())   this->cascade->add(ByHourCounter::init(this->rr->byHour));

            std::vector<Counter_ptr> andCounters;
            if (!this->rr->byDay.empty())      andCounters.push_back(ByWeekDayCounter::init(this->rr->byDay, this->rr));
            if (!this->rr->byMonthDay.empty()) andCounters.push_back(ByMonthDayCounter::init(this->rr->byMonthDay, mode));
            bool usedDayInc = false;
            if (andCounters.empty()) {
                andCounters.push_back(DayInc::init(static_cast<unsigned>(this->rr->interval)));
                usedDayInc = true;
            }
            this->cascade->add(BySetPosCounter::init(ByAndCounter::init(andCounters), this->rr->bySetPos));

            if (!this->rr->byMonth.empty()) {
                this->cascade->add(ByMonthCounter::init(this->rr->byMonth));
                this->cascade->add(YearInc::init(1));
            } else if (!usedDayInc) {
                // Ensure month progression when DAILY is limited by BYDAY / BYMONTHDAY without BYMONTH
                this->cascade->add(MonthInc::init(1));
            }
            return true;
        }

        if (this->rr->freq == RRule::Freq::WEEKLY) {
            if (!this->rr->byWeekNo.empty()) {
                this->error_ = Status::error(ErrorCode::ICAL_ERROR, "BYWEEKNO is N/A");
                log_error("%s", this->error_.message.c_str());
                return false;
            }
            if (!this->rr->byYearDay.empty()) {
                this->error_ = Status::error(ErrorCode::ICAL_ERROR, "BYYEARDAY is N/A");
                log_error("%s", this->error_.message.c_str());
                return false;
            }
            if (!this->rr->byMonthDay.empty()) {
                this->error_ = Status::error(ErrorCode::ICAL_ERROR, "BYMONTHDAY is N/A");
                log_error("%s", this->error_.message.c_str());
                return false;
            }

            if (!this->rr->bySecond.empty()) this->cascade->add(BySecondCounter::init(this->rr->bySecond));
            if (!this->rr->byMinute.empty()) this->cascade->add(ByMinuteCounter::init(this->rr->byMinute));
            if (!this->rr->byHour.empty())   this->cascade->add(ByHourCounter::init(this->rr->byHour));

            Counter_ptr weekDays = !this->rr->byDay.empty()
                ? ByWeekDayCounter::init(this->rr->byDay, this->rr)
                : ByWeekDayCounter::init(RRule::Day_pair(0, base.dayOfWeek()), this->rr);
            this->cascade->add(BySetPosCounter::init(weekDays, this->rr->bySetPos));

            if (!this->rr->byMonth.empty()) {
                std::vector<Counter_ptr> andCounters;
                if (this->rr->interval > 1) {
                    this->error_ = Status::error(
                        ErrorCode::NOT_IMPLEMENTED,
                        "RRULE:FREQ=WEEKLY;INTERVAL>1;BYMONTH=... not implemented");
                    log_error("%s", this->error_.message.c_str());
                    return false;
                }
                andCounters.push_back(ByMonthCounter::init(this->rr->byMonth));
                this->cascade->add(ByAndCounter::init(andCounters));
                this->cascade->add(YearInc::init(1));
            } else {
                this->cascade->add(WeekInc::init(static_cast<unsigned>(this->rr->interval), this->rr->wkst));
            }
            return true;
        }

        if (this->rr->freq == RRule::Freq::MONTHLY) {
            if (!this->rr->byWeekNo.empty()) {
                this->error_ = Status::error(ErrorCode::ICAL_ERROR, "BYWEEKNO is N/A");
                log_error("%s", this->error_.message.c_str());
                return false;
            }
            if (!this->rr->byYearDay.empty()) {
                this->error_ = Status::error(ErrorCode::ICAL_ERROR, "BYYEARDAY is N/A");
                log_error("%s", this->error_.message.c_str());
                return false;
            }

            if (!this->rr->bySecond.empty()) this->cascade->add(BySecondCounter::init(this->rr->bySecond));
            if (!this->rr->byMinute.empty()) this->cascade->add(ByMinuteCounter::init(this->rr->byMinute));
            if (!this->rr->byHour.empty())   this->cascade->add(ByHourCounter::init(this->rr->byHour));

            if (!this->rr->byDay.empty()) {
                std::vector<Counter_ptr> andCounters;
                andCounters.push_back(ByWeekDayCounter::init(this->rr->byDay, this->rr));
                if (!this->rr->byMonthDay.empty()) {
                    andCounters.push_back(ByMonthDayCounter::init(this->rr->byMonthDay, mode));
                }
                this->cascade->add(BySetPosCounter::init(ByAndCounter::init(andCounters), this->rr->bySetPos));
            } else if (!this->rr->byMonthDay.empty()) {
                this->cascade->add(BySetPosCounter::init(
                    ByMonthDayCounter::init(this->rr->byMonthDay, mode), this->rr->bySetPos));
            } else {
                this->cascade->add(ByMonthDayCounter::init(static_cast<int>(base.day), mode));
            }

            if (!this->rr->byMonth.empty()) {
                this->cascade->add(ByMonthCounter::init(this->rr->byMonth));
                this->cascade->add(YearInc::init(1));
            } else {
                this->cascade->add(MonthInc::init(static_cast<unsigned>(this->rr->interval)));
            }
            return true;
        }

        if (this->rr->freq == RRule::Freq::YEARLY) {
            if (!this->rr->bySecond.empty()) this->cascade->add(BySecondCounter::init(this->rr->bySecond));
            if (!this->rr->byMinute.empty()) this->cascade->add(ByMinuteCounter::init(this->rr->byMinute));
            if (!this->rr->byHour.empty())   this->cascade->add(ByHourCounter::init(this->rr->byHour));

            if (!this->rr->byDay.empty()) {
                std::vector<Counter_ptr> andCounters;
                std::vector<Counter_ptr> extraCounters;
                andCounters.push_back(ByWeekDayCounter::init(this->rr->byDay, this->rr));

                if (!this->rr->byYearDay.empty()) {
                    andCounters.push_back(ByYearDayCounter::init(this->rr->byYearDay, mode));
                }
                if (!this->rr->byMonthDay.empty()) {
                    andCounters.push_back(ByMonthDayCounter::init(this->rr->byMonthDay, mode));
                }
                if (!this->rr->byWeekNo.empty()) {
                    extraCounters.push_back(ByWeekNoCounter::init(this->rr->byWeekNo, this->rr->wkst));
                }
                if (!this->rr->byMonth.empty()) {
                    extraCounters.push_back(ByMonthCounter::init(this->rr->byMonth));
                }
                this->cascade->add(BySetPosCounter::init(ByAndCounter::init(andCounters), this->rr->bySetPos));
                this->cascade->add(extraCounters);
            } else if (!this->rr->byYearDay.empty()) {
                this->cascade->add(BySetPosCounter::init(
                    ByYearDayCounter::init(this->rr->byYearDay, mode), this->rr->bySetPos));
            } else if (!this->rr->byMonthDay.empty()) {
                this->cascade->add(BySetPosCounter::init(
                    ByMonthDayCounter::init(this->rr->byMonthDay, mode), this->rr->bySetPos));
                if (!this->rr->byMonth.empty()) {
                    this->cascade->add(ByMonthCounter::init(this->rr->byMonth));
                } else {
                    this->cascade->add(ByMonthCounter::init(base.month));
                }
            } else if (!this->rr->byWeekNo.empty()) {
                this->cascade->add(ByWeekNoCounter::init(this->rr->byWeekNo, this->rr->wkst));
            } else if (!this->rr->byMonth.empty()) {
                this->cascade->add(ByMonthDayCounter::init(static_cast<int>(base.day), mode));
                this->cascade->add(ByMonthCounter::init(this->rr->byMonth));
            } else {
                this->cascade->add(ByMonthDayCounter::init(static_cast<int>(base.day), mode));
                this->cascade->add(ByMonthCounter::init(base.month));
            }

            this->cascade->add(YearInc::init(static_cast<unsigned>(this->rr->interval)));
            return true;
        }

        return false;
    }

    void RRuleIter::str(ostream& out) const {
        this->cascade->str(out);
    }
}

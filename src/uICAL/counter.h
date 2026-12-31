/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_bycounter_h
#define uical_bycounter_h

#include <vector>
#include "uICAL/types.h"
#include "uICAL/base.h"
#include "uICAL/datestamp.h"

namespace uICAL {
    class Counter : public Base {
        public:
            using ptr = std::shared_ptr<Counter>;

            Counter() = default;
            virtual ~Counter() = default;

            virtual bool reset(const DateStamp& base);
            virtual bool next() { return true; }
            virtual DateStamp value() const { return this->base; }

            // Optional O(1) fast-forward to a period <= target (used for top-level IncCounters)
            virtual void advanceTo(const DateStamp& target) { (void)target; }

            virtual bool syncLock(const DateStamp& from, const DateStamp& now) const = 0;
            virtual const string name() const = 0;

            virtual void str(ostream& out) const override;

        protected:
            virtual void wrap() = 0;

            DateStamp base;
    };

    // Explicit comparator for Counter_ptr (avoids overloading std::shared_ptr operators)
    struct CounterPtrLess {
        bool operator()(const Counter_ptr& a, const Counter_ptr& b) const {
            return a->value() < b->value();
        }
    };

    template <typename T>
    class CounterT : public Counter {
        protected:
            using value_t = T;
            using values_t = std::vector<T>;
            using it_t = typename values_t::const_iterator;

        public:
            virtual ~CounterT() = default;

            virtual bool next() override {
                if (this->values.empty()) return false;
                ++this->it;
                if (this->it == this->values.end()) {
                    this->wrap();
                    return false;
                }
                return true;
            }

            virtual void str(ostream& out) const override {
                out << "<" << this->name() << " " << this->values << ">";
            }

        protected:
            explicit CounterT(const values_t& values) : values(values), it(this->values.begin()) {}

            virtual void wrap() override {
                this->it = this->values.begin();
            }

            const values_t values;
            it_t it;
    };

    class BySecondCounter : public CounterT<unsigned> {
        public:
            static Counter_ptr init(const values_t& values);
            static Counter_ptr init(value_t value);

            explicit BySecondCounter(const values_t& values) : CounterT(values) {}

            DateStamp value() const override;
            bool syncLock(const DateStamp& from, const DateStamp& now) const override;
            const string name() const override;
    };

    class ByMinuteCounter : public CounterT<unsigned> {
        public:
            static Counter_ptr init(const values_t& values);
            static Counter_ptr init(value_t value);

            explicit ByMinuteCounter(const values_t& values) : CounterT(values) {}

            bool reset(const DateStamp& base) override;
            DateStamp value() const override;
            bool syncLock(const DateStamp& from, const DateStamp& now) const override;
            const string name() const override;
    };

    class ByHourCounter : public CounterT<unsigned> {
        public:
            static Counter_ptr init(const values_t& values);
            static Counter_ptr init(value_t value);

            explicit ByHourCounter(const values_t& values) : CounterT(values) {}

            bool reset(const DateStamp& base) override;
            DateStamp value() const override;
            bool syncLock(const DateStamp& from, const DateStamp& now) const override;
            const string name() const override;
    };

    class ByMonthDayCounter : public CounterT<int> {
        public:
            static Counter_ptr init(const values_t& values, InvalidDateMode mode = InvalidDateMode::SKIP);
            static Counter_ptr init(value_t value, InvalidDateMode mode = InvalidDateMode::SKIP);

            ByMonthDayCounter(const values_t& values, InvalidDateMode mode)
            : CounterT(values), mode(mode), resolvedIdx(0) {}

            bool reset(const DateStamp& base) override;
            DateStamp value() const override;
            bool next() override;
            bool syncLock(const DateStamp& from, const DateStamp& now) const override;
            const string name() const override;

        protected:
            InvalidDateMode mode;
            std::vector<unsigned> resolvedDays;
            size_t resolvedIdx;
    };

    class ByWeekNoCounter : public CounterT<unsigned> {
        public:
            static Counter_ptr init(const values_t& values, DateTime::Day wkst = DateTime::Day::MON);
            static Counter_ptr init(value_t value, DateTime::Day wkst = DateTime::Day::MON);

            ByWeekNoCounter(const values_t& values, DateTime::Day wkst)
            : CounterT(values), wkst(wkst) {}

            DateStamp value() const override;
            bool syncLock(const DateStamp& from, const DateStamp& now) const override;
            const string name() const override;

        protected:
            DateTime::Day wkst;
    };

    class ByMonthCounter : public CounterT<unsigned> {
        public:
            static Counter_ptr init(const values_t& values);
            static Counter_ptr init(value_t value);

            explicit ByMonthCounter(const values_t& values) : CounterT(values) {}

            bool reset(const DateStamp& base) override;
            DateStamp value() const override;
            bool syncLock(const DateStamp& from, const DateStamp& now) const override;
            const string name() const override;
    };

    class ByYearDayCounter : public CounterT<int> {
        public:
            static Counter_ptr init(const values_t& values, InvalidDateMode mode = InvalidDateMode::SKIP);
            static Counter_ptr init(value_t value, InvalidDateMode mode = InvalidDateMode::SKIP);

            ByYearDayCounter(const values_t& values, InvalidDateMode mode)
            : CounterT(values), mode(mode), resolvedIdx(0) {}

            bool reset(const DateStamp& base) override;
            DateStamp value() const override;
            bool next() override;
            bool syncLock(const DateStamp& from, const DateStamp& now) const override;
            const string name() const override;

        protected:
            InvalidDateMode mode;
            std::vector<unsigned> resolvedOffsets;
            size_t resolvedIdx;
    };

    class IncCounter : public Counter {
        public:
            explicit IncCounter(unsigned interval) : interval(interval >= 1 ? interval : 1) {}

            void str(ostream& out) const override;

            bool syncLock(const DateStamp& from, const DateStamp& now) const override {
                (void)from;
                (void)now;
                return true;
            }

        protected:
            void wrap() override {}

            const unsigned interval;
    };

    class SecondInc : public IncCounter {
        public:
            static Counter_ptr init(unsigned interval);
            explicit SecondInc(unsigned interval) : IncCounter(interval) {}

            bool reset(const DateStamp& base) override;
            bool next() override;
            void advanceTo(const DateStamp& target) override;
            const string name() const override;
    };

    class MinuteInc : public IncCounter {
        public:
            static Counter_ptr init(unsigned interval);
            explicit MinuteInc(unsigned interval) : IncCounter(interval) {}

            bool reset(const DateStamp& base) override;
            bool next() override;
            void advanceTo(const DateStamp& target) override;
            const string name() const override;
    };

    class HourInc : public IncCounter {
        public:
            static Counter_ptr init(unsigned interval);
            explicit HourInc(unsigned interval) : IncCounter(interval) {}

            bool reset(const DateStamp& base) override;
            bool next() override;
            void advanceTo(const DateStamp& target) override;
            const string name() const override;
    };

    class DayInc : public IncCounter {
        public:
            static Counter_ptr init(unsigned interval);
            explicit DayInc(unsigned interval) : IncCounter(interval) {}

            bool next() override;
            void advanceTo(const DateStamp& target) override;
            const string name() const override;
    };

    class WeekInc : public IncCounter {
        public:
            static Counter_ptr init(unsigned interval, DateTime::Day wkst);
            WeekInc(unsigned interval, DateTime::Day wkst) : IncCounter(interval), wkst(wkst) {}

            bool reset(const DateStamp& base) override;
            bool next() override;
            void advanceTo(const DateStamp& target) override;
            const string name() const override;

        protected:
            DateTime::Day wkst;
    };

    class MonthInc : public IncCounter {
        public:
            static Counter_ptr init(unsigned interval);
            explicit MonthInc(unsigned interval) : IncCounter(interval) {}

            bool reset(const DateStamp& base) override;
            bool next() override;
            void advanceTo(const DateStamp& target) override;
            const string name() const override;
    };

    class YearInc : public IncCounter {
        public:
            static Counter_ptr init(unsigned interval);
            explicit YearInc(unsigned interval) : IncCounter(interval) {}

            bool reset(const DateStamp& base) override;
            bool next() override;
            void advanceTo(const DateStamp& target) override;
            const string name() const override;
    };
}
#endif

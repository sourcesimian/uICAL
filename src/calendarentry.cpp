/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/calendarentry.h"

namespace uICAL {
    CalendarEntry::CalendarEntry()
    : _type(Type::NONE)
    {}

    CalendarEntry::CalendarEntry(Type type, const string& summary, const DateTime& start)
    : _type(type)
    , _summary(summary)
    , _start(start)
    {}

    CalendarEntry::CalendarEntry(Type type, const string& summary, const DateTime& start, const DatePeriod& span)
    : _type(type)
    , _summary(summary)
    , _start(start)
    , _span(span)
    {}

    CalendarEntry::CalendarEntry(Type type,
                                 const string& uid,
                                 const string& summary,
                                 const string& location,
                                 const DateTime& start,
                                 const DatePeriod& span)
    : _type(type)
    , _uid(uid)
    , _summary(summary)
    , _location(location)
    , _start(start)
    , _span(span)
    {}

    CalendarEntry::Type CalendarEntry::type() const {
        return this->_type;
    }

    string CalendarEntry::asString(Type type) {
        switch (type) {
            case Type::EVENT: return "EVENT";
            case Type::NONE:
            default:          return "UNKNOWN";
        }
    }

    const string& CalendarEntry::uid() const {
        return this->_uid;
    }

    const string& CalendarEntry::summary() const {
        return this->_summary;
    }

    const string& CalendarEntry::location() const {
        return this->_location;
    }

    DateTime CalendarEntry::start() const {
        return this->_start;
    }

    DateTime CalendarEntry::end() const {
        return this->_start + this->_span;
    }

    DatePeriod CalendarEntry::span() const {
        return this->_span;
    }

    seconds_t CalendarEntry::startEpoch() const {
        return this->_start.epochSeconds();
    }

    seconds_t CalendarEntry::endEpoch() const {
        return (this->_start + this->_span).epochSeconds();
    }

    bool CalendarEntry::isAllDay() const {
        return this->_start.isDateOnly();
    }

    void CalendarEntry::str(ostream& out) const {
        out << "Calendar " << asString(this->_type) << ": " << this->_summary << uICAL::endl;
        out << " - start: " << this->_start << uICAL::endl;
        out << " - span: " << this->_span << uICAL::endl;
    }
}

#include "../catch.hpp"

#include "uICAL.h"

#include <sstream>
#include <string>

namespace {
    // Minimal legacy-style custom istream that only overrides get()
    // (verifies default readLine() and peek() keep custom streams compatible).
    class MinimalGetOnlyStream : public uICAL::istream {
        public:
            explicit MinimalGetOnlyStream(const std::string& data) : data(data), pos(0) {}

            int get() override {
                if (pos >= data.size()) return -1;
                return static_cast<unsigned char>(data[pos++]);
            }

        private:
            std::string data;
            size_t pos;
    };
}

TEST_CASE("Compat::implicit_conversions_and_invalid_date_mode", "[uICAL][Compat]") {
    // Verify implicit construction from string / seconds_t works as in v0.0.5
    uICAL::string dtStr("20200229T100000Z");
    uICAL::DateTime dt = dtStr;
    uICAL::DateStamp ds = uICAL::string("20200229T100000");
    uICAL::DatePeriod dp = 3600;
    REQUIRE(dt.valid());
    REQUIRE(ds.valid());
    REQUIRE(dp.totalSeconds() == 3600);

    // Verify global setInvalidDateMode / getInvalidDateMode still drives defaults
    uICAL::InvalidDateMode saved = uICAL::getInvalidDateMode();
    uICAL::setInvalidDateMode(uICAL::InvalidDateMode::BACKWARD);
    REQUIRE(uICAL::getInvalidDateMode() == uICAL::InvalidDateMode::BACKWARD);

    auto rr = uICAL::new_ptr<uICAL::RRule>("FREQ=YEARLY;COUNT=2", dtStr);
    uICAL::RRuleIter it(rr, uICAL::DateTime(), uICAL::DateTime("20250101T000000Z"));
    REQUIRE(it.next());
    REQUIRE(it.now().as_str() == "20200229T100000Z");
    REQUIRE(it.next());
    REQUIRE(it.now().as_str() == "20210228T100000Z");

    // Restore default
    uICAL::setInvalidDateMode(saved);
    REQUIRE(uICAL::getInvalidDateMode() == uICAL::InvalidDateMode::SKIP);
}

TEST_CASE("Compat::minimal_custom_istream_and_streaming_calendar_iter", "[uICAL][Compat]") {
    const std::string ics =
        "BEGIN:VCALENDAR\r\n"
        "VERSION:2.0\r\n"
        "BEGIN:VEVENT\r\n"
        "UID:compat-1\r\n"
        "DTSTART:20260501T090000Z\r\n"
        "DTEND:20260501T100000Z\r\n"
        "SUMMARY:First Event\r\n"
        "END:VEVENT\r\n"
        "BEGIN:VEVENT\r\n"
        "UID:compat-2\r\n"
        "DTSTART:20260502T090000Z\r\n"
        "DTEND:20260502T100000Z\r\n"
        "SUMMARY:Second Event\r\n"
        "END:VEVENT\r\n"
        "END:VCALENDAR\r\n";

    // 1. Legacy Calendar::load + CalendarIter works on a get()-only custom stream
    {
        MinimalGetOnlyStream stm(ics);
        auto cal = uICAL::Calendar::load(stm);
        REQUIRE(cal != nullptr);
        uICAL::CalendarIter it(cal, uICAL::DateTime("20260501T000000Z"), uICAL::DateTime("20260510T000000Z"));
        REQUIRE(it.ok());
        REQUIRE(it.next());
        REQUIRE(it.current()->summary() == "First Event");
        REQUIRE(it.next());
        REQUIRE(it.current()->summary() == "Second Event");
        REQUIRE(!it.next());
    }

    // 2. Streaming CalendarIter(istream&, ...) delivers O(k) streaming behind the existing API
    {
        MinimalGetOnlyStream stm(ics);
        uICAL::CalendarIter it(stm,
                               uICAL::DateTime("20260501T000000Z"),
                               uICAL::DateTime("20260510T000000Z"),
                               1);
        REQUIRE(it.ok());
        REQUIRE(it.next());
        REQUIRE(it.current()->summary() == "First Event");
        REQUIRE(!it.next());
    }
}

TEST_CASE("Compat::legacy_load_strict_vs_lenient", "[uICAL][Compat]") {
    const char* badEventIcs =
        "BEGIN:VCALENDAR\r\n"
        "VERSION:2.0\r\n"
        "BEGIN:VEVENT\r\n"
        "SUMMARY:Missing DTSTART\r\n"
        "END:VEVENT\r\n"
        "BEGIN:VEVENT\r\n"
        "DTSTART:20260501T090000Z\r\n"
        "DTEND:20260501T100000Z\r\n"
        "SUMMARY:Valid Event\r\n"
        "END:VEVENT\r\n"
        "END:VCALENDAR\r\n";

    // Strict legacy default rejects malformed VEVENT
    {
        uICAL::istream_cstr stm(badEventIcs);
        uICAL::Calendar_ptr cal;
        uICAL::TZMap_ptr tzmap;
        uICAL::Status st = uICAL::Calendar::load(stm, cal, tzmap);
        REQUIRE(!st.ok());
        REQUIRE(st.code == uICAL::ErrorCode::VALUE_ERROR);
    }

    // Opt-in lenient mode skips malformed VEVENT and parses valid ones
    {
        uICAL::istream_cstr stm(badEventIcs);
        uICAL::Calendar_ptr cal;
        uICAL::TZMap_ptr tzmap;
        uICAL::Status st = uICAL::Calendar::load(stm, cal, tzmap, uICAL::ParseOptions::lenient());
        REQUIRE(st.ok());
        REQUIRE(cal != nullptr);
        REQUIRE(cal->eventCount() == 1);
    }
}

TEST_CASE("NoExceptions::status_error_surfacing", "[uICAL][NoExceptions]") {
    // 1. RRuleIter surfaces invalid RFC 5545 combinations via status() without throwing
    {
        uICAL::DateTime dtstart("20260101T090000Z");
        auto rr = uICAL::new_ptr<uICAL::RRule>("FREQ=DAILY;BYWEEKNO=1", dtstart);
        uICAL::RRuleIter it(rr, uICAL::DateTime(), uICAL::DateTime("20261231T000000Z"));
        REQUIRE(!it.next());
        REQUIRE(!it.ok());
        REQUIRE(it.status().code == uICAL::ErrorCode::ICAL_ERROR);
        uICAL::DateTime cur;
        REQUIRE(!it.current(cur));
    }

    // 2. Streaming CalendarIter surfaces negative range via status() without throwing
    {
        uICAL::istream_cstr stm("BEGIN:VCALENDAR\r\nEND:VCALENDAR\r\n");
        uICAL::CalendarIter it(stm,
                               uICAL::DateTime("20260510T000000Z"),
                               uICAL::DateTime("20260501T000000Z"));
        REQUIRE(!it.ok());
        REQUIRE(it.status().code == uICAL::ErrorCode::VALUE_ERROR);
        REQUIRE(!it.next());
    }

    // 3. TZ::parse and TZMap::add non-throwing error reporting
    {
        uICAL::TZ tz;
        REQUIRE(!uICAL::TZ::parse("INVALID", tz));
        REQUIRE(uICAL::TZ::parse("+0530", tz));
        REQUIRE(tz.offset() == 330);

        uICAL::TZMap tzmap;
        uICAL::Status st;
        REQUIRE(!tzmap.add("Bad/Zone", "BAD", "NOT_AN_OFFSET", &st));
        REQUIRE(!st.ok());
        REQUIRE(st.code == uICAL::ErrorCode::VALUE_ERROR);

        REQUIRE(tzmap.add("Good/Zone", "GOOD", "+0200", &st));
        REQUIRE(st.ok());
        REQUIRE(tzmap.getOffset("Good/Zone") == 120);
    }
}

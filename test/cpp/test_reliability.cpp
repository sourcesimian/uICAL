#include "../catch.hpp"

#include "uICAL.h"

#include <sstream>
#include <string>
#include <vector>

namespace {
    // Simulates a hostile TCP/TLS stream returning 1 byte at a time with chunk boundaries
    // splitting folded lines, CRLFs, and blank lines.
    class OneByteStream : public uICAL::istream {
        public:
            explicit OneByteStream(const std::string& data) : data(data), pos(0) {}

            int peek() override {
                if (pos >= data.size()) return -1;
                return static_cast<unsigned char>(data[pos]);
            }

            int get() override {
                if (pos >= data.size()) return -1;
                return static_cast<unsigned char>(data[pos++]);
            }

            bool readLine(char* out, size_t cap, size_t* outLen, bool* truncated) override {
                if (!out || cap < 2) return false;
                if (truncated) *truncated = false;
                size_t w = 0;
                bool sawAny = false;
                while (pos < data.size()) {
                    char c = data[pos++];
                    sawAny = true;
                    if (c == '\r') continue;
                    if (c == '\n') {
                        out[w] = '\0';
                        if (outLen) *outLen = w;
                        return true;
                    }
                    if (w + 1 < cap) out[w++] = c;
                    else if (truncated) *truncated = true;
                }
                out[w] = '\0';
                if (outLen) *outLen = w;
                return sawAny;
            }

            size_t position() const { return pos; }

        private:
            std::string data;
            size_t pos;
    };
}

TEST_CASE("Reliability::filter_before_unfold_and_valarm_isolation", "[uICAL][Reliability]") {
    // Giant 8KB folded DESCRIPTION + VALARM with SUMMARY:Alarm notification + UTF-8 + trailing fold space
    std::string ics =
        "BEGIN:VCALENDAR\r\n"
        "VERSION:2.0\r\n"
        "BEGIN:VEVENT\r\n"
        "DTSTART;VALUE=DATE:20270315\r\n"
        "DTEND;VALUE=DATE:20270316\r\n"
        "UID:alarm-test-1\r\n"
        "DESCRIPTION:Start of giant description\r\n";
    for (int i = 0; i < 120; ++i) {
        ics += " This is folded line " + std::to_string(i) + " with UTF-8 \xE2\x80\x99 \xC2\xA3 \xE2\x84\xA2 \xE2\x86\x92 and text\r\n";
    }
    ics +=
        "SUMMARY:Quarterly review\\, notes \r\n"
        " from 2027..\r\n"
        "BEGIN:VALARM\r\n"
        "ACTION:EMAIL\r\n"
        "TRIGGER:-P2DT7H0M0S\r\n"
        "SUMMARY:Alarm notification\r\n"
        "END:VALARM\r\n"
        "END:VEVENT\r\n"
        "\r\n"
        "END:VCALENDAR\r\n"
        "GARBAGE_AFTER_END_THAT_MUST_NOT_BE_READ\r\n";

    OneByteStream stm(ics);
    uICAL::ParseOptions opts;
    opts.maxLineLength = 256;
    opts.requireEndCalendar = true;

    std::vector<uICAL::CalendarEntry> events;
    uICAL::Status st = uICAL::Calendar::collectUpcoming(
        stm,
        uICAL::DateTime("20270301T000000Z"),
        uICAL::DateTime("20270331T000000Z"),
        8,
        events,
        opts);

    REQUIRE(st.ok());
    REQUIRE(events.size() == 1);
    // Unescaped comma + preserved trailing space across fold + NOT overwritten by VALARM SUMMARY!
    REQUIRE(events[0].summary() == "Quarterly review, notes from 2027..");
    // Stopped immediately at END:VCALENDAR without peeking into trailing garbage
    REQUIRE(stm.position() < ics.size());
}

TEST_CASE("Reliability::quoted_params_and_distinct_dtend_tzid", "[uICAL][Reliability]") {
    const char* ics =
        "BEGIN:VCALENDAR\r\n"
        "VERSION:2.0\r\n"
        "BEGIN:VTIMEZONE\r\n"
        "TZID:Europe/London\r\n"
        "BEGIN:DAYLIGHT\r\n"
        "TZOFFSETFROM:+0000\r\n"
        "TZOFFSETTO:+0100\r\n"
        "TZNAME:BST\r\n"
        "DTSTART:19700329T010000\r\n"
        "RRULE:FREQ=YEARLY;BYMONTH=3;BYDAY=-1SU\r\n"
        "END:DAYLIGHT\r\n"
        "BEGIN:STANDARD\r\n"
        "TZOFFSETFROM:+0100\r\n"
        "TZOFFSETTO:+0000\r\n"
        "TZNAME:GMT\r\n"
        "DTSTART:19701025T020000\r\n"
        "RRULE:FREQ=YEARLY;BYMONTH=10;BYDAY=-1SU\r\n"
        "END:STANDARD\r\n"
        "END:VTIMEZONE\r\n"
        "BEGIN:VTIMEZONE\r\n"
        "TZID:Australia/Sydney\r\n"
        "BEGIN:STANDARD\r\n"
        "TZOFFSETFROM:+1100\r\n"
        "TZOFFSETTO:+1000\r\n"
        "TZNAME:AEST\r\n"
        "DTSTART:19700405T030000\r\n"
        "RRULE:FREQ=YEARLY;BYMONTH=4;BYDAY=1SU\r\n"
        "END:STANDARD\r\n"
        "BEGIN:DAYLIGHT\r\n"
        "TZOFFSETFROM:+1000\r\n"
        "TZOFFSETTO:+1100\r\n"
        "TZNAME:AEDT\r\n"
        "DTSTART:19701004T020000\r\n"
        "RRULE:FREQ=YEARLY;BYMONTH=10;BYDAY=1SU\r\n"
        "END:DAYLIGHT\r\n"
        "END:VTIMEZONE\r\n"
        "BEGIN:VEVENT\r\n"
        "UID:dst-winter\r\n"
        "DTSTART;TZID=\"Europe/London\":20260115T090000\r\n"
        "DTEND:20260115T100000Z\r\n"
        "ATTENDEE;CN=\"Doe; John: Jr\";ROLE=REQ-PARTICIPANT:mailto:j@example.com\r\n"
        "SUMMARY:Winter London Meeting\r\n"
        "END:VEVENT\r\n"
        "BEGIN:VEVENT\r\n"
        "UID:dst-summer\r\n"
        "DTSTART;TZID=Europe/London:20260715T090000\r\n"
        "DURATION:PT45M\r\n"
        "SUMMARY:Summer London Meeting\r\n"
        "END:VEVENT\r\n"
        "BEGIN:VEVENT\r\n"
        "UID:sydney-dst\r\n"
        "DTSTART;TZID=Australia/Sydney:20260115T110000\r\n"
        "DURATION:PT1H\r\n"
        "SUMMARY:Sydney Summer Meeting\r\n"
        "END:VEVENT\r\n"
        "END:VCALENDAR\r\n";

    uICAL::istream_cstr stm(ics);
    uICAL::TZMap_ptr tzmap;
    std::vector<uICAL::CalendarEntry> events;
    uICAL::Status st = uICAL::Calendar::collectUpcoming(
        stm,
        uICAL::DateTime("20260101T000000Z"),
        uICAL::DateTime("20261231T235959Z"),
        10,
        events,
        uICAL::ParseOptions(),
        &tzmap);

    REQUIRE(st.ok());
    REQUIRE(events.size() == 3);

    // Sydney summer (Jan) = UTC+11 => 11:00 local == 00:00 UTC!
    REQUIRE(events[0].summary() == "Sydney Summer Meeting");
    REQUIRE(events[0].startEpoch() == uICAL::DateTime("20260115T000000Z").epochSeconds());

    // London winter (Jan) = GMT (+0000, TZOFFSETTO!) => 09:00 local == 09:00 UTC!
    REQUIRE(events[1].summary() == "Winter London Meeting");
    REQUIRE(events[1].startEpoch() == uICAL::DateTime("20260115T090000Z").epochSeconds());
    REQUIRE(events[1].endEpoch() == uICAL::DateTime("20260115T100000Z").epochSeconds());

    // London summer (Jul) = BST (+0100) => 09:00 local == 08:00 UTC, DURATION PT45M!
    REQUIRE(events[2].summary() == "Summer London Meeting");
    REQUIRE(events[2].startEpoch() == uICAL::DateTime("20260715T080000Z").epochSeconds());
    REQUIRE(events[2].span().totalSeconds() == 45 * 60);
}

TEST_CASE("Reliability::exdate_cancelled_and_recurrence_id_override", "[uICAL][Reliability]") {
    const char* ics =
        "BEGIN:VCALENDAR\r\n"
        "VERSION:2.0\r\n"
        "BEGIN:VEVENT\r\n"
        "UID:standup-1\r\n"
        "DTSTART:20260105T090000Z\r\n"
        "DTEND:20260105T093000Z\r\n"
        "RRULE:FREQ=DAILY;COUNT=4\r\n"
        "EXDATE:20260106T090000Z\r\n"
        "SUMMARY:Daily Standup\r\n"
        "END:VEVENT\r\n"
        "BEGIN:VEVENT\r\n"
        "UID:standup-1\r\n"
        "RECURRENCE-ID:20260107T090000Z\r\n"
        "DTSTART:20260107T140000Z\r\n"
        "DTEND:20260107T143000Z\r\n"
        "SUMMARY:Daily Standup (Moved)\r\n"
        "END:VEVENT\r\n"
        "BEGIN:VEVENT\r\n"
        "UID:cancelled-1\r\n"
        "DTSTART:20260106T120000Z\r\n"
        "DTEND:20260106T130000Z\r\n"
        "STATUS:CANCELLED\r\n"
        "SUMMARY:Cancelled Lunch\r\n"
        "END:VEVENT\r\n"
        "END:VCALENDAR\r\n";

    uICAL::istream_cstr stm(ics);
    std::vector<uICAL::CalendarEntry> events;
    uICAL::Status st = uICAL::Calendar::collectUpcoming(
        stm,
        uICAL::DateTime("20260101T000000Z"),
        uICAL::DateTime("20260110T000000Z"),
        10,
        events);

    REQUIRE(st.ok());
    // Expected: Jan 5 09:00, Jan 7 14:00 (moved), Jan 8 09:00 (Jan 6 excluded, Jan 7 09:00 overridden, Cancelled Lunch skipped)
    REQUIRE(events.size() == 3);
    REQUIRE(events[0].start().as_str() == "20260105T090000Z");
    REQUIRE(events[1].start().as_str() == "20260107T140000Z");
    REQUIRE(events[1].summary() == "Daily Standup (Moved)");
    REQUIRE(events[2].start().as_str() == "20260108T090000Z");
}

TEST_CASE("Reliability::rrule_edge_cases_and_o1_fast_forward", "[uICAL][Reliability]") {
    // 1. O(1) fast-forward from 2010 to 2026 on a DAILY rule without COUNT
    {
        uICAL::DateTime dtstart("20100101T090000Z");
        auto rr = uICAL::new_ptr<uICAL::RRule>("FREQ=DAILY;INTERVAL=3", dtstart);
        uICAL::RRuleIter it(rr, uICAL::DateTime("20261225T000000Z"), uICAL::DateTime("20261231T235959Z"));
        REQUIRE(it.next());
        REQUIRE(it.now().epochSeconds() >= uICAL::DateTime("20261225T000000Z").epochSeconds());
    }

    // 2. Leap-day yearly recurrence must NOT throw ImplementationError in SKIP mode
    {
        uICAL::DateTime dtstart("20200229T100000Z");
        auto rr = uICAL::new_ptr<uICAL::RRule>("FREQ=YEARLY;COUNT=3", dtstart, uICAL::InvalidDateMode::SKIP);
        uICAL::RRuleIter it(rr, uICAL::DateTime(), uICAL::DateTime("20350101T000000Z"));
        REQUIRE(it.next()); REQUIRE(it.now().as_str() == "20200229T100000Z");
        REQUIRE(it.next()); REQUIRE(it.now().as_str() == "20240229T100000Z");
        REQUIRE(it.next()); REQUIRE(it.now().as_str() == "20280229T100000Z");
        REQUIRE(!it.next());
    }

    // 3. BYYEARDAY=-1 must land on Dec 31, not Jan 1 of next year
    {
        uICAL::DateTime dtstart("20250101T120000Z");
        auto rr = uICAL::new_ptr<uICAL::RRule>("FREQ=YEARLY;BYYEARDAY=-1;COUNT=2", dtstart);
        uICAL::RRuleIter it(rr, uICAL::DateTime(), uICAL::DateTime());
        REQUIRE(it.next()); REQUIRE(it.now().as_str() == "20251231T120000Z");
        REQUIRE(it.next()); REQUIRE(it.now().as_str() == "20261231T120000Z");
        REQUIRE(!it.next());
    }

    // 4. BYDAY=5MO must skip months with only 4 Mondays (never spill into next month!)
    {
        uICAL::DateTime dtstart("20250101T090000Z");
        auto rr = uICAL::new_ptr<uICAL::RRule>("FREQ=MONTHLY;BYDAY=5MO;COUNT=2", dtstart);
        uICAL::RRuleIter it(rr, uICAL::DateTime(), uICAL::DateTime("20260101T000000Z"));
        REQUIRE(it.next()); REQUIRE(it.now().as_str() == "20250331T090000Z");
        REQUIRE(it.next()); REQUIRE(it.now().as_str() == "20250630T090000Z");
        REQUIRE(!it.next());
    }

    // 5. BYSETPOS out-of-range must NOT read out of bounds
    {
        uICAL::DateTime dtstart("20250201T090000Z");
        auto rr = uICAL::new_ptr<uICAL::RRule>("FREQ=MONTHLY;BYDAY=MO;BYSETPOS=5;COUNT=1", dtstart);
        uICAL::RRuleIter it(rr, uICAL::DateTime(), uICAL::DateTime("20260101T000000Z"));
        REQUIRE(it.next());
        REQUIRE(it.now().as_str() == "20250331T090000Z");
    }

    // 6. INTERVAL=0 and malformed BYDAY must be rejected cleanly
    {
        uICAL::DateTime dtstart("20250101T090000Z");
        uICAL::RRule_ptr out;
        REQUIRE(!uICAL::RRule::parse("FREQ=DAILY;INTERVAL=0", dtstart, out));
        REQUIRE(!uICAL::RRule::parse("FREQ=WEEKLY;BYDAY=M", dtstart, out));
        REQUIRE(!uICAL::RRule::parse("FREQ=YEARLY;BYMONTH=0", dtstart, out));
    }
}

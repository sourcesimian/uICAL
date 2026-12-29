#include "../catch.hpp"

#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <fstream>
#include <map>

#include "uICAL.h"

using test_f = std::function<void(std::string, std::string, std::string, std::vector<std::string>, std::vector<std::string>, const uICAL::TZMap_ptr)>;

static std::tuple<std::string, std::string, bool>
format_diff(const std::vector<std::string>& expected, const std::vector<std::string>& results)
{
    auto join = [](const std::vector<std::string>& v) {
        std::ostringstream oss;
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (i) oss << " ";
            oss << v[i];
        }
        return oss.str();
    };

    std::string exp = join(expected);
    std::string res = join(results);

    const std::size_t len = std::max(exp.size(), res.size());
    exp.resize(len, ' ');
    res.resize(len, ' ');

    bool fail = false;
    for (std::size_t i = 0; i < len; ++i) {
        if (exp[i] == res[i]) {
            if (res[i] != ' ')
                res[i] = '^';
        } else {
            fail = true;
        }
    }
    return {exp, res, fail};
}

static void run_tests(const std::string& dat_file, const std::string& timezone_file, test_f test)
{
    std::ifstream input(dat_file);

    uICAL::TZMap_ptr tzmap = uICAL::new_ptr<uICAL::TZMap>();
    {
        std::ifstream tzIn(timezone_file);
        if (!tzIn.is_open()) {
            FAIL("Cannot open: " << timezone_file);
        }
        uICAL::istream_stl ical(tzIn);
        auto skipEvents = [](const uICAL::VEvent&) { return false; };
        uICAL::Calendar::load(ical, tzmap, skipEvents);
    }

    std::string dtstart;
    std::string rrule;
    std::vector<std::string> excludes;
    std::vector<std::string> expected;

    int i = 1;
    for (std::string line; std::getline(input, line); )
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find('#') == 0) {
            // ignore comments
        } else if (line.find("DTSTART") == 0) {
            dtstart = line;
        } else if (line.find("RRULE") == 0) {
            rrule = line;
        } else if (line.find("EXDATE") == 0) {
            excludes.push_back(line);
        } else if (line.find(" - ") == 0) {
            expected.push_back(line.substr(3));
        } else if (!dtstart.empty() && !rrule.empty() && !expected.empty() &&
                   (line.empty() || line[0] == ' ')) {
            try {
                test(dtstart, rrule, expected[0], excludes, expected, tzmap);
            } catch (const uICAL::Error& e) {
                WARN("uICAL::Error " << e.message.c_str());
            } catch (const std::exception& e) {
                WARN("std::exception " << e.what());
            }
            dtstart.clear();
            rrule.clear();
            excludes.clear();
            expected.clear();
        } else if (line.empty() || line[0] == ' ') {
            dtstart.clear();
            rrule.clear();
            excludes.clear();
            expected.clear();
        } else {
            FAIL("! bad line (" << i << "): \"" << line << "\"");
        }
        ++i;
    }
}

void test_basic(std::string dtstart, std::string rrule, std::string begin,
                std::vector<std::string> excludes, std::vector<std::string> expected,
                const uICAL::TZMap_ptr tzmap) {
    uICAL::VLine_ptr ldtstart = uICAL::new_ptr<uICAL::VLine>(dtstart);
    uICAL::VLine_ptr lrrule = uICAL::new_ptr<uICAL::VLine>(rrule);

    uICAL::string tzid = ldtstart->getParam("TZID");
    uICAL::DateTime start = !tzid.empty()
        ? uICAL::DateTime(ldtstart->value, tzid, tzmap)
        : uICAL::DateTime(ldtstart->value);

    try {
        uICAL::DateTime rrBegin;
        if (!begin.empty()) {
            rrBegin = uICAL::DateTime(begin);
        }

        uICAL::RRule_ptr rr = uICAL::new_ptr<uICAL::RRule>(lrrule->value, start);
        for (const std::string& exclude : excludes) {
            uICAL::VLine_ptr excl = uICAL::new_ptr<uICAL::VLine>(exclude);
            rr->exclude(uICAL::DateTime(excl->value));
        }

        uICAL::RRuleIter_ptr occ = uICAL::new_ptr<uICAL::RRuleIter>(rr, rrBegin, uICAL::DateTime());

        std::vector<std::string> results;
        for (const auto& expItem : expected) {
            if (expItem == "...") break;
            if (!occ->next()) break;
            results.push_back(occ->now().as_str().substr(0, 15));
        }
        if (occ->next()) {
            results.push_back("...");
        }

        auto diff = format_diff(expected, results);
        std::string exp, res;
        bool fail;
        std::tie(exp, res, fail) = diff;
        if (fail) {
            FAIL("FAIL: " << start.as_str() << " " << rrule << "\n" <<
                 " ccc: " << occ->as_str() << "\n" <<
                 " exp: " << exp << "\n" <<
                 " res: " << res);
        } else {
            REQUIRE(true);
        }
    } catch (const uICAL::Error& e) {
        FAIL("EXEP: " << start.as_str() << " " << rrule << "\n" <<
             " msg: " << e.message);
    }
}

TEST_CASE("RRule::rrule_txt", "[uICAL][RRule]") {
    run_tests("test/data/rrule.txt", "test/data/ical_timezone.txt", test_basic);
}

TEST_CASE("RRule::test2", "[uICAL][RRule]") {
    uICAL::string rrule("FREQ=DAILY;COUNT=4");
    uICAL::DateTime dtstart("19970902T090000");

    auto rr = uICAL::RRuleIter(
        uICAL::new_ptr<uICAL::RRule>(rrule, dtstart),
        uICAL::DateTime(), uICAL::DateTime());

    REQUIRE_THROWS_WITH(rr.now(), "RecurrenceError: Not yet initialised, call next() first");

    REQUIRE(rr.next() == true);
    REQUIRE(rr.now().as_str() == "19970902T090000");

    REQUIRE(rr.next() == true);
    REQUIRE(rr.now().as_str() == "19970903T090000");

    REQUIRE(rr.next() == true);
    REQUIRE(rr.now().as_str() == "19970904T090000");

    REQUIRE(rr.next() == true);
    REQUIRE(rr.now().as_str() == "19970905T090000");

    REQUIRE(rr.next() == false);
    REQUIRE_THROWS_WITH(rr.now(), "RecurrenceError: No more occurrences");
}

TEST_CASE("RRULE::str", "[uICAL][RRule]") {
    uICAL::DateTime dtstart("19970902T090000");
    uICAL::RRule_ptr rrule = uICAL::new_ptr<uICAL::RRule>("FREQ=DAILY;COUNT=4", dtstart);
    REQUIRE(rrule->as_str() == "RRULE:FREQ=DAILY;INTERVAL=1;COUNT=4;WKST=MO");

    // Regression: WEEKLY and YEARLY frequencyAsString typos fixed
    REQUIRE(uICAL::RRule("FREQ=WEEKLY", dtstart).as_str() == "RRULE:FREQ=WEEKLY;INTERVAL=1;WKST=MO");
    REQUIRE(uICAL::RRule("FREQ=YEARLY", dtstart).as_str() == "RRULE:FREQ=YEARLY;INTERVAL=1;WKST=MO");
}

TEST_CASE("RRULE::empty", "[uICAL][RRule]") {
    uICAL::DateTime dtstart("19970902T090000");
    auto rrule = uICAL::RRule("", dtstart);
    REQUIRE(rrule.as_str() == "RRULE:FREQ=DAILY;INTERVAL=1;COUNT=1;WKST=MO");
}

TEST_CASE("RRULE::bad_freq", "[uICAL][RRule]") {
    uICAL::DateTime dtstart("19970902T090000");
    REQUIRE_THROWS_WITH(uICAL::RRule("FREQ=FORTNIGHTLY", dtstart), "ParseError: Unknown RRULE:FREQ type: FORTNIGHTLY");
}

TEST_CASE("RRULE::negative_range", "[uICAL][RRule]") {
    uICAL::DateTime dtstart("19970902T090000");
    REQUIRE_THROWS_WITH(
        uICAL::RRuleIter(uICAL::new_ptr<uICAL::RRule>("", dtstart),
                         uICAL::DateTime("19970902T090000"),
                         uICAL::DateTime("19970901T090000")),
        "ValueError: Begin and end describe a negative range"
    );
}

TEST_CASE("RRULE::negative_end", "[uICAL][RRule]") {
    uICAL::DateTime dtstart("19970902T090000");
    auto rruleIt = uICAL::RRuleIter(uICAL::new_ptr<uICAL::RRule>("", dtstart),
                                    uICAL::DateTime("19970802T090000"),
                                    uICAL::DateTime("19970901T090000"));
    REQUIRE(rruleIt.next() == false);
}

TEST_CASE("RRULE::done_before_begin", "[uICAL][RRule]") {
    uICAL::DateTime dtstart("19970902T090000");
    auto rruleIt = uICAL::RRuleIter(uICAL::new_ptr<uICAL::RRule>("FREQ=DAILY;WKST=MO;COUNT=10", dtstart),
                                    uICAL::DateTime("19971102T090000"),
                                    uICAL::DateTime("19971130T090000"));
    REQUIRE(rruleIt.next() == false);
}

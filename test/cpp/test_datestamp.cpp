#include "../catch.hpp"

#include <cstdio>
#include <iostream>
#include <map>

#include "uICAL.h"

uICAL::DateStamp ds(const std::string& value) {
    uICAL::DateTime dt(value);
    return dt.datestamp();
}

void cmp_datestamp(const std::string& test, const uICAL::DateStamp& res, const uICAL::DateStamp& exp) {
    REQUIRE(res == exp);
    if (res != exp) {
        std::cout << "FAIL: " << test << std::endl;
        std::cout << " res: " << res.as_str() << std::endl;
        std::cout << " exp: " << exp.as_str() << std::endl;
    }
}

TEST_CASE("DateStamp::test1", "[uICAL][DateStamp]") {
    using namespace uICAL;

    DateStamp dt1;

    // Leap year - February rollover
    dt1 = ds("19840228T090000");
    dt1.incDay(1);
    cmp_datestamp("Leap year - February rollover 1", dt1, ds("19840229T090000"));
    dt1.incDay(1);
    cmp_datestamp("Leap year - February rollover 2", dt1, ds("19840301T090000"));

    // Non leap year - February rollover
    dt1 = ds("19850228T090000");
    dt1.incDay(1);
    cmp_datestamp("Non leap year - February rollover", dt1, ds("19850301T090000"));

    // September roll over
    dt1 = ds("19970929T090000");
    dt1.incDay(1);
    cmp_datestamp("September roll over 1", dt1, ds("19970930T090000"));
    dt1.incDay(1);
    cmp_datestamp("September roll over 2", dt1, ds("19971001T090000"));
}

TEST_CASE("DateStamp::decMonth_and_decDay", "[uICAL][DateStamp]") {
    using namespace uICAL;

    // Regression: decMonth(1) from January must land on December, not November!
    DateStamp jan = ds("20250115T090000");
    jan.decMonth(1);
    REQUIRE(jan == ds("20241215T090000"));

    DateStamp jan12 = ds("20250115T090000");
    jan12.decMonth(12);
    REQUIRE(jan12 == ds("20240115T090000"));

    // Regression: decDay(1) from Jan 1 must land on Dec 31 of previous year!
    DateStamp ny = ds("20250101T000000");
    ny.decDay(1);
    REQUIRE(ny == ds("20241231T000000"));

    // Pre-1970 dates must work cleanly
    DateStamp pre = ds("19650512T083000");
    REQUIRE(pre.year == 1965);
    REQUIRE(pre.month == 5);
    REQUIRE(pre.day == 12);
    pre.decDay(12);
    REQUIRE(pre == ds("19650430T083000"));
}

TEST_CASE("DateStamp::weekNo", "[uICAL][DateStamp]") {
    using namespace uICAL;

    auto t = [](const std::string& datetime, DateTime::Day dayOfWeek, unsigned weekNo) {
        DateStamp dt = ds(datetime);
        REQUIRE(dt.dayOfWeek() == dayOfWeek);
        REQUIRE(dt.weekNo() == weekNo);
    };

    t("19960101T090000", DateTime::Day::MON, 1);
    t("19960107T090000", DateTime::Day::SUN, 1);
    t("19960108T090000", DateTime::Day::MON, 2);

    t("19910101T090000", DateTime::Day::TUE, 1);
    t("19910106T090000", DateTime::Day::SUN, 1);
    t("19910107T090000", DateTime::Day::MON, 2);

    t("19970101T090000", DateTime::Day::WED, 1);
    t("19970105T090000", DateTime::Day::SUN, 1);
    t("19970106T090000", DateTime::Day::MON, 2);

    t("19980101T090000", DateTime::Day::THU, 1);
    t("19980104T090000", DateTime::Day::SUN, 1);
    t("19980105T090000", DateTime::Day::MON, 2);

    t("19990101T090000", DateTime::Day::FRI, 53);
    t("19990103T090000", DateTime::Day::SUN, 53);
    t("19990104T090000", DateTime::Day::MON, 1);

    t("20000101T090000", DateTime::Day::SAT, 52);
    t("20000102T090000", DateTime::Day::SUN, 52);
    t("20000103T090000", DateTime::Day::MON, 1);

    t("20060101T090000", DateTime::Day::SUN, 52);
    t("20060102T090000", DateTime::Day::MON, 1);
}

static const char* datetime1 = "20191016T102000Z";
static const char* datetime2 = "20200605T064937Z";

TEST_CASE("DateStamp::str", "[uICAL][DateStamp]") {
    uICAL::DateTime dt1(datetime1);
    uICAL::DateTime dt2(datetime2);

    REQUIRE(dt1.as_str() == datetime1);

    auto diff = dt2 - dt1;
    REQUIRE(diff.as_str() == "P232DT20H29M37S");

    auto d = dt2.datestamp();
    REQUIRE(d.as_str() == "20200605T064937");
}

TEST_CASE("DateStamp::throw", "[uICAL][DateStamp]") {
    REQUIRE_THROWS_AS(uICAL::DateStamp("20200605T064937-"), uICAL::ValueError);
    REQUIRE_THROWS_AS(uICAL::DateStamp("YYYY0605T064937"), uICAL::ValueError);
    REQUIRE_THROWS_AS(uICAL::DateStamp("2020MM05T064937"), uICAL::ValueError);
    REQUIRE_THROWS_AS(uICAL::DateStamp("202006DDT064937"), uICAL::ValueError);
    REQUIRE_THROWS_AS(uICAL::DateStamp("20200605x064937"), uICAL::ValueError);
    REQUIRE_THROWS_AS(uICAL::DateStamp("20200605T244937"), uICAL::ValueError);
    REQUIRE_THROWS_AS(uICAL::DateStamp("20200605T066037"), uICAL::ValueError);
    REQUIRE_THROWS_AS(uICAL::DateStamp("20200605T064975"), uICAL::ValueError);
    // Regression: Feb 31 and non-digit minutes must be rejected
    REQUIRE_THROWS_AS(uICAL::DateStamp("20250231T000000"), uICAL::ValueError);
    REQUIRE_THROWS_AS(uICAL::DateStamp("20250101T12X000"), uICAL::ValueError);
}

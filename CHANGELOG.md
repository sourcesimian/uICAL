# Changelog

---

## [2.0.0] - 2026-12-28

### Added
- Single-pass constant-memory streaming APIs: `Calendar::collectUpcoming()` and `Calendar::forEachOccurrence()`.
- Non-throwing `uICAL::Status` / `ErrorCode` APIs and `-DUICAL_NO_EXCEPTIONS` support (`Error` now derives from `std::exception` when exceptions are enabled).
- `ParseOptions` configuration struct (replaces global mutable `InvalidDateMode` state).
- Buffered 512-byte Arduino `istream_Stream` with optional caller-supplied (PSRAM) buffer, `Client&` disconnect detection, timeout tracking, and FreeRTOS yielding; plus zero-copy `istream_cstr`.
- Filter-before-unfold `VLineStream` with 1-line lookahead (eliminates `Stream::peek()` TCP packet-split bugs and multi-KB `DESCRIPTION` heap churn).
- Dynamic `VTIMEZONE` DST support (`STANDARD` + `DAYLIGHT` transitions for Northern and Southern hemispheres).
- Full RFC 5545 property support: `EXDATE` (multiple/comma-separated), `RDATE`, `DURATION`, `STATUS:CANCELLED`, `RECURRENCE-ID` overrides, quoted parameter values, case-insensitive parsing, and RFC 5545 text unescaping.
- O(1) fast-forward seeking in `RRuleIter` for unbounded recurrences without `COUNT`.

### Fixed
- Stack buffer overflows in `string::fmt()` and `_logging_msg()`.
- Undefined behavior in `std::isspace(char)` on UTF-8 bytes, `BySetPosCounter` out-of-bounds indexing, `ByMonth=0` OOB lookup, `parseByDay` underflow, and null pointer dereferences.
- `TZMap` reading `TZOFFSETFROM` (DST offset) instead of `TZOFFSETTO` (standard offset).
- `DateStamp::decMonth(1)` from January skipping December and landing on November.
- `ByYearDayCounter` negative offset off-by-one (`BYYEARDAY=-1`) and `ByWeekDayCounter` spillover (`BYDAY=5MO`).
- `Cascade::resetCascade()` throwing `ImplementationError` on leap-day yearly recurrences in `SKIP` mode.
- `RRule::frequencyAsString()` typos (`"WEELKY"`, `"WEEKLY"` for `YEARLY`) and `INTERVAL=0` infinite loops.
- `VLineStream` stripping significant trailing spaces at fold boundaries (`rtrim`) and peeking past `END:VCALENDAR`.
- `VEvent` applying `DTSTART`'s `TZID` to `DTEND`, and allocating full `RRule`/`TZ` objects on the heap for non-recurring/UTC events.
- Pre-1970 date underflow and `EpochTime::NaN` colliding with year 2106.
- CPython `PyDict_SetItemString` reference leaks and unconstructed `std::shared_ptr` UB in `python-module/`.

---

## [0.0.6] - 2026-08-05

Fixed

- Prevented a null pointer dereference when parsing VTIMEZONE entries that omit TZNAME, as produced by some Outlook calendar exports. The timezone offset is now used as the fallback display name. Contributed by @94xhn in #37.

---

## [0.0.5] - 2026-02-24

### Added
- Timezone aware coersion of unaware datetime parameters from DTSTART
- Python binding capability expanded to support improved testing

### Changed
- RRULE tests aligned with icalendar.org examples (explicit UTC UNTIL, corrected expectations)
- RRULE tests now load TZIDs from `ical_timezone.txt`
- Tests are now timezone aware, and more strictly verify expected bounds of RRULE generation

### Fixed
- UNTIL fixed and handling corrected for timezone-aware recurrences.
- COUNT with EXDATEs now emits the correct number of occurrences.

---

## [0.0.4] - 2026-02-21

### Added
- `InvalidDateMode` enum to control handling of invalid recurrence dates:
  - `SKIP` (strict RFC 5545 default)
  - `BACKWARD` (calendar-style fallback behavior)
- Runtime configuration via `getInvalidDateMode()` / `setInvalidDateMode()`.
- Support for DATE-only (`YYYYMMDD`) values for all-day events.
- Additional test coverage for recurrence edge cases.

### Changed
- MONTHLY and YEARLY recurrences now correctly default to `DTSTART`’s day and month when BY* parts are absent.
- Improved internal counter synchronization and cascade seeking logic.
- Refactored Arduino `readuntil()` to support arbitrarily long lines while preserving fixed chunk size.
- Improved C++ STL example and documentation.

### Fixed
- Correct handling of invalid recurrence dates per RFC 5545:
  - `BYMONTHDAY` skips invalid days (e.g. 31 in February).
  - `BYYEARDAY=366` only valid in leap years.
- Fixed `BYDAY` seeking when `DTSTART` does not match any specified weekday.
- Prevented crashes when optional VEVENT properties (`DTEND`, `SUMMARY`) are missing.
- Corrected internal date comparison logic and year/day validation bugs.

---

## [0.0.3] - 2025-07-31

### Changed
- Updated Docker development environment to better support pull request contributions.

---

## [0.0.2] - 2025-01-27

### Changed
- Version updates in `library.json`, `library.properties`, and `setup.py` to force Arduino Library Manager refresh.
- Merged improvements and fixes from contributors.

### Fixed
- Added missing `<stdexcept>` include.
- Improved line folding support per RFC 5545.
- String handling fixes for ESP32 compatibility.
- Removed rogue characters and whitespace handling issues.
- General parser robustness improvements.

### Added
- Python test for line folding behavior.
- Support for RFC 5545 line folding (content lines beginning with whitespace are unfolded correctly).

---

## [0.0.1] - 2020-09-20

### Added
- Initial public release.
- Basic iCalendar parsing support.
- Arduino compatibility.
- Inclusion in Arduino Library Manager.

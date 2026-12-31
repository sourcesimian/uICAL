# uICAL v2.0.0 Improvements

This document summarizes the fixes, clean-ups, and architectural refactorings implemented in `uICAL` v2.0.0 to enable reliable, constant-memory parsing of real-world RFC 5545 `.ics` feeds (such as large Google Calendar, Outlook/Exchange, and Apple Calendar exports) on both embedded microcontrollers (ESP32 / ESP32-S2 / ESP32-S3 / ESP8266) and desktop C++11+ environments.

---

## Phase 1 — Stability, Memory Safety & Streaming Reliability

### 1. Buffered, Lookahead-Based Streaming Reader (No `Stream::peek()`)
* **Files:** [`src/uICAL/stream.h`](src/uICAL/stream.h), [`src/stream.cpp`](src/stream.cpp), [`src/uICAL/vlinestream.h`](src/uICAL/vlinestream.h), [`src/vlinestream.cpp`](src/vlinestream.cpp)
* **What changed:**
  * Replaced byte-by-byte `Stream::readBytesUntil()` and non-blocking `Stream::peek()` (which broke line unfolding across TCP/TLS packet boundaries and suffered `int -> char` EOF truncation on unsigned-`char` platforms) with a buffered 512-byte chunk reader (`istream_Stream`).
  * Added an optional caller-supplied external buffer (e.g., PSRAM on ESP32), a `Client&` overload to cleanly distinguish socket disconnect from read timeout, `timedOut()` / `bytesRead()` diagnostics, and periodic FreeRTOS `vTaskDelay()` / Arduino `yield()` calls so lwIP is never starved.
  * Added zero-copy `istream_cstr` for parsing in-memory buffers on both Arduino and C++ STL.
  * Rebuilt `VLineStream` around a fixed-capacity 1-line lookahead buffer (`lineBuf` / `nextBuf`), strict RFC 5545 §3.1 folding (`' '` or `'\t'` only, not `std::isspace`), clean blank-line skipping, preservation of significant trailing spaces at fold boundaries (stripping only `\r`/`\n`), and immediate stop at `END:VCALENDAR` to prevent mbedTLS EOF (`-76`) stalls.

### 2. Filter-Before-Unfold & Iterative Component Parsing
* **Files:** [`src/uICAL/vobjectstream.h`](src/uICAL/vobjectstream.h), [`src/vobjectstream.cpp`](src/vobjectstream.cpp), [`src/vobject.cpp`](src/vobject.cpp)
* **What changed:**
  * Replaced recursive `VObjectStream::loadObject()` with an iterative stack-based parser bounded by `ParseOptions::maxComponentDepth` (default `8`), eliminating task stack overflow risk on FreeRTOS.
  * Wired the active component whitelist directly into `VLineStream` so ignored properties (`DESCRIPTION`, `ATTENDEE`, `ORGANIZER`, `X-*`) and ignored subcomponents (`VALARM`, including `VALARM`'s own `SUMMARY`) are skipped on the wire *before* unfolding continuation lines—eliminating multi-kilobyte heap churn and fragmentation.
  * Added exact `END:` tag tracking so stray `END:` lines cannot silently abort calendar parsing.

### 3. Memory Safety, Buffer Overflow & Undefined Behavior Fixes
* **Stack buffer overflows fixed:**
  * Replaced unbounded `sprintf` into a 40-byte stack buffer in [`src/uICAL/string.h`](src/uICAL/string.h) (`string::fmt()`) with bounds-checked `snprintf` into a 64-byte buffer.
  * Fixed unsigned underflow in [`src/uICAL/logging.h`](src/uICAL/logging.h) (`_logging_msg()`) when the log prefix exceeds `UICAL_LOGGING_MAX_LEN`.
* **Undefined behavior & OOB reads fixed:**
  * Fixed `std::isspace(char)` UB on UTF-8 multi-byte characters (`>= 0x80`) in [`src/string.cpp`](src/string.cpp) and [`src/vlinestream.cpp`](src/vlinestream.cpp).
  * Added bounds checking and chronological sorting in [`src/bysetposcounter.cpp`](src/bysetposcounter.cpp) (`BySetPosCounter::reset()`), guarding out-of-range and zero `BYSETPOS` values.
  * Guarded `last_day_of_month_common_year()` against `month == 0` / `> 12` in [`src/datecalc.cpp`](src/datecalc.cpp).
  * Added strict digit/range validation for `DateStamp::parse()` (rejecting invalid dates like Feb 31 and non-digit fields) and all `RRULE` keys (`INTERVAL >= 1`, `COUNT >= 0`, `BY*` bounds, `BYDAY` token length `>= 2` to prevent `size_t` underflow).
  * Added null and empty-container guards across `Calendar::load()`, `ByAndCounter`, `Cascade`, `TZ`, and `operator<<(ostream&, shared_ptr<T>)`.

### 4. Date, Recurrence & Timezone Bug Fixes
* **Fixed `TZOFFSETFROM` vs `TZOFFSETTO`:** [`src/tzmap.cpp`](src/tzmap.cpp) now reads `TZOFFSETTO` (active offset) instead of `TZOFFSETFROM` (pre-transition offset), fixing the 1-hour winter shift on DST timezones such as `Europe/London`, `America/New_York`, and `Australia/Sydney`.
* **Fixed `DateStamp::decMonth()` off-by-one:** Replaced the buggy loop in [`src/datestamp.cpp`](src/datestamp.cpp) (where `decMonth(1)` from January skipped December and landed on November, corrupting `decDay()` across Jan 1) with O(1) modular month/day arithmetic.
* **Fixed pre-1970 dates & `EpochTime::NaN`:** Changed `days_from_civil()` / `civil_from_days()` / `weekday_from_days()` / `to_dhms()` in [`src/datecalc.cpp`](src/datecalc.cpp) to signed 64-bit arithmetic, allowed years `1..9999` (supporting pre-1970 birthdays and Outlook `1601` timezone rules), changed `EpochTime::NaN` from `(unsigned)-1` (year 2106) to `std::numeric_limits<seconds_t>::min()`, and removed 32-bit `unsigned` truncation in `EpochTime::ymd()`.
* **Fixed recurrence counter bugs:**
  * Fixed `ByYearDayCounter` negative offset off-by-one (`BYYEARDAY=-1` now lands on Dec 31 instead of Jan 1 of the next year) in [`src/counter.cpp`](src/counter.cpp).
  * Fixed `ByWeekDayCounter` spillover (`BYDAY=5MO` in 4-Monday months no longer spills into the next month) in [`src/byweekdaycounter.cpp`](src/byweekdaycounter.cpp).
  * Fixed `Cascade::resetCascade()` throwing `ImplementationError` on leap-day yearly recurrences (`Feb 29` in `SKIP` mode) and added retry safety caps in [`src/cascade.cpp`](src/cascade.cpp).
  * Fixed `ByAndCounter::reset()` ignoring sub-counter `reset()` failures in [`src/byandcounter.cpp`](src/byandcounter.cpp).
  * Fixed `RRule::frequencyAsString()` typos (`"WEELKY"` and `"WEEKLY"` for `YEARLY`) and `RRuleIter::start()` missing first-occurrence `expired()` / `excluded()` checks.

### 5. Python Binding Leak & UB Fixes
* **Files:** [`python-module/calendar.cpp`](python-module/calendar.cpp), [`python-module/rrule.cpp`](python-module/rrule.cpp), [`python-module/datetime.cpp`](python-module/datetime.cpp), [`python-module/tzmap.cpp`](python-module/tzmap.cpp), [`python-module/vline.cpp`](python-module/vline.cpp), [`python-module/uical.cpp`](python-module/uical.cpp)
* **What changed:**
  * Fixed CPython reference leaks where `PyDict_SetItemString()` was called without `Py_DECREF` on newly created `PyObject*` values (previously leaking 4 objects per `Calendar.current()` call), and restored `Py_DECREF(m)` on module init error paths.
  * Fixed UB from assigning `std::shared_ptr` inside raw `tp_alloc` memory by using placement `new` in `tp_new` and explicit `~shared_ptr()` calls in `tp_dealloc`, and caught `const uICAL::Error&` by const reference.

---

## Phase 2 — Embedded Memory & Performance

### 1. Single-Pass Constant-Memory Streaming APIs
* **Files:** [`src/uICAL/calendar.h`](src/uICAL/calendar.h), [`src/calendar.cpp`](src/calendar.cpp), [`src/uICAL/calendarentry.h`](src/uICAL/calendarentry.h), [`src/calendarentry.cpp`](src/calendarentry.cpp)
* **What changed:**
  * Added `Calendar::collectUpcoming()` (streams an `.ics` feed once and keeps at most `maxEvents` chronologically sorted, deduplicated occurrences within `[begin, end]` in `O(maxEvents)` RAM, including `RECURRENCE-ID` override reconciliation).
  * Added `Calendar::forEachOccurrence()` (invokes a user callback for each occurrence in `[begin, end]` in `O(1)` RAM with early-stop support).
  * Added non-throwing `uICAL::Status` / `uICAL::ErrorCode` APIs across `Calendar`, `VEvent`, `RRule`, `DateTime`, `DateStamp`, `DatePeriod`, `VLine`, `VLineStream`, and `VObjectStream`, plus `-DUICAL_NO_EXCEPTIONS` support ([`src/uICAL/error.h`](src/uICAL/error.h)). When exceptions are enabled, `uICAL::Error` inherits from `std::exception`.
  * Extended `CalendarEntry` with `uid()`, `location()`, `span()`, `startEpoch()`, `endEpoch()`, and `isAllDay()`.

### 2. Heap Allocation & Footprint Reduction
* **Nullable `VEvent::rrule`:** Non-recurring events no longer allocate an `RRule` (~380 B) or build a `Cascade`/`RRuleIter`; [`src/veventiter.cpp`](src/veventiter.cpp) evaluates them via a zero-allocation fast path.
* **Singleton `TZ::utc()`:** Eliminated per-timestamp heap allocation of `TZ("Z")` in [`src/tz.cpp`](src/tz.cpp) and [`src/datetime.cpp`](src/datetime.cpp).
* **Single-allocation smart pointers & contiguous `ostream`:** Updated `new_ptr` in [`src/uICAL/types.h`](src/uICAL/types.h) to use `std::make_shared` with perfect forwarding, replaced `ostream`'s `std::vector<string>` with a single pre-reserved buffer in [`src/stream.cpp`](src/stream.cpp), and restored implicit move semantics on `uICAL::string` (plus `string(String&&)` on Arduino).

### 3. O(1) Recurrence Fast-Forwarding & Min-Heap Iteration
* **Files:** [`src/uICAL/counter.h`](src/uICAL/counter.h), [`src/counter.cpp`](src/counter.cpp), [`src/rruleiter.cpp`](src/rruleiter.cpp), [`src/veventiter.cpp`](src/veventiter.cpp), [`src/calendariter.cpp`](src/calendariter.cpp)
* **What changed:**
  * Added `IncCounter::advanceTo(target)` on `YearInc`, `MonthInc`, `WeekInc`, `DayInc`, `HourInc`, `MinuteInc`, and `SecondInc` so unbounded recurring events starting years in the past jump directly to `range_begin` in O(1) instead of stepping through thousands of historical occurrences.
  * Updated `VEventIter` to pass `range_begin - span` into `RRuleIter` (allowing O(1) rejection of expired `UNTIL` rules and O(1) fast-forwarding while preserving in-progress events).
  * Added `maxRRuleIterations` and optional `yieldCallback` safeguards to prevent ESP32 FreeRTOS watchdog resets.
  * Switched `CalendarIter` from O(N) `std::min_element` + `vector::erase` to an O(log N) `std::make_heap` / `pop_heap` / `push_heap` min-heap.

---

## Phase 3 — Full RFC 5545 Fidelity, Clean-ups & Documentation

### 1. RFC 5545 Feature Completeness
* **Dynamic DST transitions:** [`src/tzmap.cpp`](src/tzmap.cpp) parses both `STANDARD` and `DAYLIGHT` observances (including yearly `RRULE`s) and evaluates Northern and Southern hemisphere DST transitions dynamically per timestamp. Fixed `TZMap::findId()` to prioritize exact `TZID` matches before `TZNAME` fallbacks and made lookups `const`.
* **Event & recurrence properties:** Wired multiple and comma-separated `EXDATE` and `RDATE` lines, `DURATION` parsing ([`src/dateperiod.cpp`](src/dateperiod.cpp)), `STATUS:CANCELLED` filtering, `RECURRENCE-ID` override handling, distinct `DTEND` `TZID` parsing (replacing fragile `value + tzid` string concatenation), floating-time comparison compatibility, and RFC 7529 `SKIP=OMIT|BACKWARD` (while gracefully ignoring unknown extension keys like `RSCALE`/`X-*`).
* **Content-line compliance:** Rewrote [`src/vline.cpp`](src/vline.cpp) with quote-aware `;`/`:` scanning (stripping quotes on parameter values), case-insensitive property/parameter/RRULE handling, and RFC 5545 text unescaping (`\,`, `\;`, `\\`, `\n`, `\N`) for `SUMMARY` and `LOCATION`.

### 2. Code Hygiene & Idiom Clean-ups
* Removed `std::shared_ptr` operator overloads (`Counter_ptr` and `VEventIter_ptr`) in favor of explicit comparators (`CounterPtrLess`, `VEventIterPtrLess`, `VEventIterPtrGreater`).
* Replaced `ByWeekDayCounter`'s dangling `const RRule_ptr&` member with copied value fields.
* Switched all `Counter` subclasses from `protected` inheritance + C-style casts to `public` inheritance + `std::make_shared`.
* Replaced global mutable `g_invalidDateMode` with per-call `ParseOptions::invalidDateMode` for thread safety.
* Fixed `VLine::getParam()` to use `std::map::find()` (`const`), removed dead `offsets` vector, duplicate `Joiner::write()`, and nonsensical `DateTime + DateTime`, and fixed case-sensitive `uICAL/*.h` path in [`Makefile`](Makefile).

### 3. Tests, Examples & Documentation
* Updated [`examples/SimpleESP32/SimpleESP32.ino`](examples/SimpleESP32/SimpleESP32.ino), [`examples/SimpleESP8266/SimpleESP8266.ino`](examples/SimpleESP8266/SimpleESP8266.ino), [`examples/CppSTLIterate/CppSTLIterate.cpp`](examples/CppSTLIterate/CppSTLIterate.cpp), and [`examples/sonoff-basic/lib/uICalRelay/src/uICALRelay.cpp`](examples/sonoff-basic/lib/uICalRelay/src/uICALRelay.cpp).
* Updated existing Catch2 tests in `test/cpp/` and added [`test/cpp/test_reliability.cpp`](test/cpp/test_reliability.cpp) covering 1-byte chunked streaming, 8 KB folded descriptions, `VALARM` isolation, trailing fold spaces, UTF-8 text, quoted parameters, Northern/Southern DST, `DURATION`, `EXDATE`, `STATUS:CANCELLED`, `RECURRENCE-ID`, O(1) fast-forwarding, leap-day recurrences, `BYYEARDAY=-1`, `BYDAY=5MO`, and `BYSETPOS` bounds.
* Wrote comprehensive usage and API documentation in [`README.md`](README.md) and bumped metadata to `2.0.0` in [`library.json`](library.json), [`library.properties`](library.properties), [`setup.py`](setup.py), [`keywords.txt`](keywords.txt), and [`CHANGELOG.md`](CHANGELOG.md).

---

## Build Verification Summary

| Check | Toolchain / Flags | Result |
| :--- | :--- | :--- |
| C++11 STL library + logging (`src/*.cpp`) | `xtensa-esp32s3-elf-g++ -std=c++11 -Wall -Wextra -Werror -DUICAL_LOG_LEVEL=5` | **PASS** (0 errors, 0 warnings) |
| Exception-free build (`src/*.cpp`) | `xtensa-esp32s3-elf-g++ -std=c++11 -Wall -Wextra -Werror -fno-exceptions -DUICAL_NO_EXCEPTIONS` | **PASS** (0 errors, 0 warnings) |
| C++ unit tests & STL example (`test/cpp/*.cpp`, `CppSTLIterate.cpp`) | `xtensa-esp32s3-elf-g++ -std=c++11 -Wall -Wextra -DCATCH_CONFIG_NO_POSIX_SIGNALS` | **PASS** (0 errors, 0 warnings) |
| ESP32-S3 Arduino full firmware build (`SimpleESP32.ino`) | PlatformIO `pio ci` (`adafruit_feather_esp32s3`, `framework-arduinoespressif32 @ 4.0.0`, GCC 15.2.0) | **PASS** (`firmware.elf` / `firmware.bin` linked cleanly, 0 warnings in `uICAL`) |

# uICAL

**Lightweight, streaming-first RFC 5545 iCalendar parser for C++11+ and embedded / Arduino / ESP32 devices.**

`uICAL` parses `.ics` calendar feeds (Google Calendar, Outlook/Exchange, Apple Calendar, etc.) with full recurrence (`RRULE`), timezone/DST (`VTIMEZONE`), exception (`EXDATE`), and override (`RECURRENCE-ID`) support—designed from the ground up to stream large real-world calendars directly over HTTPS on resource-constrained microcontrollers (ESP32, ESP32-S2, ESP32-S3, RP2040, ESP8266) without heap exhaustion, heap fragmentation, or watchdog resets.

---

## Key Features

- **Constant-memory single-pass streaming (`O(1)` / `O(k)` RAM):** Stream multi-megabyte `.ics` feeds directly from `WiFiClientSecure` / `HTTPClient` or `std::istream` using `Calendar::collectUpcoming()` or `Calendar::forEachOccurrence()`. Only the events matching your query window are kept in memory.
- **Filter-before-unfold line reader:** Ignored properties (`DESCRIPTION`, `ATTENDEE`, `X-*`, `VALARM` subcomponents) are skipped on the wire before unfolding continuation lines—eliminating multi-kilobyte heap churn from HTML emails or Microsoft Teams invites.
- **Buffered, FreeRTOS-safe Arduino I/O:** `istream_Stream` reads in 512-byte chunks (or a caller-supplied PSRAM buffer), uses a 1-line lookahead buffer (never `Stream::peek()`), yields periodically to keep lwIP responsive on ESP32, and stops cleanly at `END:VCALENDAR` to avoid TLS close errors.
- **Full RFC 5545 recurrence & timezone support:**
  - `RRULE` (`SECONDLY` through `YEARLY`, `INTERVAL`, `COUNT`, `UNTIL`, `WKST`, `BY*`, `BYSETPOS`, RFC 7529 `SKIP=OMIT|BACKWARD`) with **O(1) fast-forward seeking** for long-running rules.
  - `VTIMEZONE` parsing with `STANDARD` + `DAYLIGHT` (`TZOFFSETTO`) dynamic DST transitions (both Northern and Southern hemispheres).
  - `EXDATE` (multiple lines & comma-separated lists), `RDATE`, `DURATION`, `STATUS:CANCELLED`, `RECURRENCE-ID` overrides, date-only all-day events, quoted parameters, case-insensitive tokens, and RFC 5545 text unescaping (`\,`, `\;`, `\\`, `\n`).
- **Exception-free & C++ exception support:** Every primary API returns a non-throwing `uICAL::Status`. Define `-DUICAL_NO_EXCEPTIONS` (or compile with `-fno-exceptions`) for zero exception overhead; when exceptions are enabled, `uICAL::Error` derives from `std::exception`.

---

## Table of Contents

- [Installation](#installation)
- [Quick Start: Arduino / ESP32 (Recommended Streaming API)](#quick-start-arduino--esp32-recommended-streaming-api)
- [Quick Start: ESP32 with PSRAM Buffer & No Exceptions](#quick-start-esp32-with-psram-buffer--no-exceptions)
- [Quick Start: Standard C++ STL](#quick-start-standard-c-stl)
- [API Reference](#api-reference)
  - [Streams (`istream` Adapters)](#streams-istream-adapters)
  - [ParseOptions](#parseoptions)
  - [Status & Error Handling](#status--error-handling)
  - [Calendar (Streaming & In-Memory)](#calendar-streaming--in-memory)
  - [CalendarEntry](#calendarentry)
  - [CalendarIter](#calendariter)
  - [DateTime, DateStamp & DatePeriod](#datetime-datestamp--dateperiod)
  - [TZMap & TZ](#tzmap--tz)
  - [RRule & RRuleIter](#rrule--rruleiter)
- [Embedded / ESP32 Best Practices](#embedded--esp32-best-practices)
- [Logging & Configuration Macros](#logging--configuration-macros)
- [Building & Testing](#building--testing)
- [License](#license)

---

## Installation

### PlatformIO
Add `uICAL` to `lib_deps` in your `platformio.ini` (pointing to your local clone or repository URL):

```ini
[env:esp32s3]
platform = espressif32
board = adafruit_feather_esp32s3
framework = arduino
lib_deps =
    file:///path/to/uICAL
```

### Arduino IDE
Copy or clone this repository into your Arduino `libraries/uICAL` folder and `#include <uICAL.h>`.

### C++11+ / CMake / Make
Compile all `src/*.cpp` files with `-Isrc -std=c++11` (or newer) and `#include <uICAL.h>`. No third-party C++ dependencies are required.

---

## Quick Start: Arduino / ESP32 (Recommended Streaming API)

For microcontrollers, always prefer `Calendar::collectUpcoming()` or `Calendar::forEachOccurrence()` over `Calendar::load()`. This evaluates each `VEVENT` as it streams off the socket and keeps only the next `N` upcoming events in memory.

```cpp
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include <uICAL.h>

bool fetchNextEvents(const char* icsUrl, std::vector<uICAL::CalendarEntry>& out) {
    WiFiClientSecure client;
    client.setInsecure(); // Or client.setCACert(rootCA);

    HTTPClient https;
    https.useHTTP10(true);           // Avoid chunked transfer framing issues
    https.setReuse(false);
    https.setConnectTimeout(15000);
    https.setTimeout(20000);
    https.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    if (!https.begin(client, icsUrl)) {
        return false;
    }

    int code = https.GET();
    if (code != HTTP_CODE_OK) {
        https.end();
        return false;
    }

    // Pass the WiFiClient (a Client&) so uICAL detects socket close vs timeout cleanly
    uICAL::istream_Stream istm(https.getStream(), /*timeoutMs=*/12000);

    time_t nowSec = time(nullptr);
    uICAL::DateTime windowBegin(static_cast<uICAL::seconds_t>(nowSec));
    uICAL::DateTime windowEnd(static_cast<uICAL::seconds_t>(nowSec + 14 * 86400));

    uICAL::ParseOptions opts;
    opts.maxLineLength = 256;          // Plenty for SUMMARY/RRULE/DTSTART; DESCRIPTION is skipped
    opts.requireEndCalendar = true;    // Detect truncated HTTP downloads
    opts.skipMalformedEvents = true;   // Don't fail the whole calendar on one bad VEVENT

    uICAL::Status st = uICAL::Calendar::collectUpcoming(
        istm, windowBegin, windowEnd, /*maxEvents=*/8, out, opts);

    https.end();

    if (!st.ok()) {
        Serial.printf("uICAL error (%d): %s\n", static_cast<int>(st.code), st.message.c_str());
        return false;
    }

    for (const auto& ev : out) {
        time_t startEpoch = static_cast<time_t>(ev.startEpoch());
        struct tm localTm {};
        localtime_r(&startEpoch, &localTm);
        Serial.printf("%04d-%02d-%02d %02d:%02d | %s\n",
                      localTm.tm_year + 1900, localTm.tm_mon + 1, localTm.tm_mday,
                      localTm.tm_hour, localTm.tm_min,
                      ev.summary().c_str());
    }
    return true;
}
```

---

## Quick Start: ESP32 with PSRAM Buffer & No Exceptions

To keep the 512-byte socket buffer off the task stack / internal SRAM, pre-allocate it in PSRAM *before* creating `WiFiClientSecure`:

```cpp
#include <esp_heap_caps.h>
#include <uICAL.h>

uint8_t* rxBuf = static_cast<uint8_t*>(
    heap_caps_malloc(512, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));

// After http.GET() == HTTP_CODE_OK:
uICAL::istream_Stream istm(https.getStream(), 12000, rxBuf, rxBuf ? 512 : 0);

uICAL::ParseOptions opts;
opts.maxLineLength = 256;
opts.requireEndCalendar = true;
opts.yieldCallback = []() { vTaskDelay(1); }; // Optional extra FreeRTOS yield per VEVENT

uICAL::Status st = uICAL::Calendar::forEachOccurrence(
    istm, windowBegin, windowEnd,
    [](const uICAL::CalendarEntry& entry) -> bool {
        Serial.println(entry.summary().c_str());
        return true; // Return false to stop streaming early
    },
    opts);

heap_caps_free(rxBuf);
```

If your project compiles with `-fno-exceptions`, define `-DUICAL_NO_EXCEPTIONS` (auto-detected if `__cpp_exceptions` is unset) and always use the `Status`-returning and `::parse()` APIs.

---

## Quick Start: Standard C++ STL

### Single-Pass Streaming (`collectUpcoming`)
```cpp
#include <fstream>
#include <iostream>
#include <vector>
#include <uICAL.h>

int main() {
    std::ifstream file("calendar.ics");
    uICAL::istream_stl istm(file);

    uICAL::DateTime begin("20261228T000000Z");
    uICAL::DateTime end("20270111T235959Z");

    std::vector<uICAL::CalendarEntry> upcoming;
    uICAL::Status st = uICAL::Calendar::collectUpcoming(istm, begin, end, 10, upcoming);
    if (!st.ok()) {
        std::cerr << "Error: " << st.message << "\n";
        return 1;
    }

    for (const auto& entry : upcoming) {
        std::cout << entry.start().as_str() << " -> "
                  << entry.end().as_str() << " : "
                  << entry.summary() << "\n";
    }
    return 0;
}
```

### In-Memory Calendar + Multiple Window Queries (`Calendar::load` + `CalendarIter`)
Use `Calendar::load()` on desktop or when you need to query the same parsed calendar across multiple time windows:

```cpp
#include <fstream>
#include <iostream>
#include <uICAL.h>

int main() {
    std::ifstream file("calendar.ics");
    uICAL::istream_stl istm(file);

    uICAL::Calendar_ptr cal;
    uICAL::TZMap_ptr tzmap = uICAL::new_ptr<uICAL::TZMap>();
    uICAL::Status st = uICAL::Calendar::load(istm, cal, tzmap);
    if (!st.ok()) {
        std::cerr << "Load failed: " << st.message << "\n";
        return 1;
    }

    uICAL::CalendarIter it(cal,
        uICAL::DateTime("20261228T000000Z"),
        uICAL::DateTime("20270131T235959Z"));

    while (it.next()) {
        auto entry = it.current();
        std::cout << entry->as_str() << "\n";
    }
    return 0;
}
```

### Zero-Copy In-Memory C-String Stream (`istream_cstr`)
Available on both Arduino and desktop STL:

```cpp
const char* icsData = "BEGIN:VCALENDAR\r\n...\r\nEND:VCALENDAR\r\n";
uICAL::istream_cstr istm(icsData);
std::vector<uICAL::CalendarEntry> out;
uICAL::Calendar::collectUpcoming(istm, begin, end, 8, out);
```

---

## API Reference

### Streams (`istream` Adapters)

| Class | Platforms | Description |
| :--- | :--- | :--- |
| `uICAL::istream_Stream(Stream&, timeoutMs, extBuf, extBufSize)` | Arduino | Buffered 512 B chunk reader for any `Stream`. |
| `uICAL::istream_Stream(Client&, timeoutMs, extBuf, extBufSize)` | Arduino | Same as above, plus `client.connected()` disconnect detection (use with `WiFiClient` / `WiFiClientSecure` / `http.getStream()`). |
| `uICAL::istream_String(const String&)` | Arduino | Reads from an Arduino `String` without copying. |
| `uICAL::istream_stl(std::istream&)` | C++ STL | Wraps `std::ifstream`, `std::istringstream`, etc. |
| `uICAL::istream_cstr(const char*, size_t)` | Both | Zero-copy reader over a raw `const char*` buffer. |

All streams expose:
- `bool timedOut() const` — `true` if the stream hit its read timeout.
- `uint32_t bytesRead() const` — total bytes consumed from the underlying stream.

### `ParseOptions`

```cpp
struct ParseOptions {
    size_t maxLineLength = 512;              // Max unfolded bytes for kept properties (ignored properties use 0 heap)
    size_t maxComponentDepth = 8;            // Max BEGIN/END nesting depth (protects small task stacks)
    bool skipMalformedEvents = true;         // Skip broken VEVENTs instead of aborting the calendar
    bool ignoreUnknownTZID = true;           // Fall back to floating time on unknown TZIDs
    bool skipCancelledEvents = true;         // Skip VEVENTs with STATUS:CANCELLED
    bool handleRecurrenceOverrides = true;   // Suppress master occurrences replaced by RECURRENCE-ID
    bool unescapeText = true;                // Unescape RFC 5545 \, \; \\ \n \N in SUMMARY & LOCATION
    bool requireEndCalendar = false;         // Fail with STREAM_TRUNCATED/STREAM_TIMEOUT if END:VCALENDAR is missing
    InvalidDateMode invalidDateMode = InvalidDateMode::SKIP; // SKIP (RFC 5545) or BACKWARD (RFC 7529)
    uint32_t maxRRuleIterations = 10000;     // Safety cap per RRULE evaluation to prevent WDT resets
    std::function<void()> yieldCallback;     // Optional periodic yield callback
};
```

### `Status` & Error Handling

```cpp
enum class ErrorCode {
    OK = 0,
    PARSE_ERROR,
    VALUE_ERROR,
    ICAL_ERROR,
    RECURRENCE_ERROR,
    TZ_CONFLICT_ERROR,
    NOT_IMPLEMENTED,
    IMPLEMENTATION_ERROR,
    STREAM_TIMEOUT,
    STREAM_TRUNCATED,
    OUT_OF_MEMORY,
};
```

`uICAL::Status` provides `ok()`, `operator bool()`, `code`, and `message`.

When exceptions are enabled (default), `uICAL::Error` inherits from `std::exception` (`what()` and `code()`), with subclasses `ParseError`, `ValueError`, `ICalError`, `RecurrenceError`, `TZAwarenessConflictError`, `NotImplementedError`, and `ImplementationError`. Always catch by `const uICAL::Error&` (or `const std::exception&`).

### `Calendar` (Streaming & In-Memory)

- **`Calendar::collectUpcoming(ical, begin, end, maxEvents, outEvents, opts, outTzMap)`**
  Streams the calendar once, keeping at most `maxEvents` chronologically sorted, deduplicated `CalendarEntry` items overlapping `[begin, end]`. Handles `VTIMEZONE` DST rules, `RRULE`, `EXDATE`, `RDATE`, `DURATION`, `STATUS:CANCELLED`, and `RECURRENCE-ID` overrides.
- **`Calendar::forEachOccurrence(ical, begin, end, onOccurrence, opts, outTzMap)`**
  Streams occurrences in `[begin, end]` directly to `bool onOccurrence(const CalendarEntry&)` in `O(1)` memory. Return `false` from the callback to stop early.
- **`Calendar::load(ical, outCal, tzmap, opts, addEvent)`** (non-throwing) & **`Calendar::load(...)`** (throwing convenience overloads)
  Loads `VEVENT`s (optionally filtered by `bool addEvent(const VEvent&)`) into an in-memory `Calendar` and links `RECURRENCE-ID` overrides to their master recurring events.

### `CalendarEntry`

| Method | Return Type | Description |
| :--- | :--- | :--- |
| `type()` | `CalendarEntry::Type` | Entry type (`EVENT`). |
| `uid()` | `const string&` | Event `UID`. |
| `summary()` | `const string&` | Event `SUMMARY` (unescaped by default). |
| `location()` | `const string&` | Event `LOCATION` (unescaped by default). |
| `start()` / `end()` | `DateTime` | Occurrence start and end times. |
| `span()` | `DatePeriod` | Occurrence duration (`end - start`). |
| `startEpoch()` / `endEpoch()` | `seconds_t` (`int64_t`) | Unix epoch seconds (UTC for aware events). |
| `isAllDay()` | `bool` | `true` for `VALUE=DATE` all-day events. |
| `as_str()` | `string` | Human-readable representation. |

### `CalendarIter`

Iterates all occurrences in an in-memory `Calendar` within `[begin, end]` in chronological order using a min-heap (`O(log N)` per step):

```cpp
uICAL::CalendarIter it(cal, begin, end, opts);
while (it.next()) {
    uICAL::CalendarEntry_ptr entry = it.current();
}
```

### `DateTime`, `DateStamp` & `DatePeriod`

- **`DateTime`**:
  - Constructors: `DateTime(seconds_t epochSec)` (UTC, zero-alloc singleton), `DateTime("20261228T090000Z")`, `DateTime("20261228")` (all-day floating), `DateTime("20261228T090000", "Europe/London", tzmap)`.
  - Non-throwing parser: `DateTime::parse(value, tzid, tzmap, out, ignoreUnknownTZID)`.
  - Accessors: `valid()`, `isDateOnly()`, `epochSeconds()`, `datestamp()`, `datestamp(targetTz)`, `as_str()`.
  - Arithmetic & comparisons: `dt1 - dt2` → `DatePeriod`, `dt ± dp` → `DateTime`, `<`, `<=`, `>`, `>=`, `==`, `!=`.
- **`DateStamp`**:
  - Supports proleptic Gregorian dates from year 1 to 9999 (including pre-1970 birthdays and Outlook `1601` timezone anchors).
  - Non-throwing strict parser: `DateStamp::parse("YYYYMMDDTHHMMSS", out)` (validates leap years and month lengths).
  - O(1) calendar math: `incYear`, `incMonth`, `decMonth`, `incWeek`, `incDay`, `decDay`, `incHour`, `incMinute`, `incSecond`, `dayOfWeek`, `dayOfYear`, `weekNo(wkst)`, `setWeekNo(n, wkst)`.
- **`DatePeriod`**:
  - `DatePeriod::parse("PT1H30M", out)` / `DatePeriod::parse("P1D", out)` / `DatePeriod::parse("-P2DT7H", out)` parses RFC 5545 `DURATION` strings.
  - `totalSeconds()` returns signed `int64_t` seconds.

### `TZMap` & `TZ`

- `TZMap` stores both `STANDARD` and `DAYLIGHT` observances from `VTIMEZONE` blocks using `TZOFFSETTO` and evaluates yearly DST transitions (`RRULE:FREQ=YEARLY;BYMONTH=...;BYDAY=...`) dynamically for any year in both Northern and Southern hemispheres.
- `TZ::utc()`, `TZ::unaware()`, and `TZ::undef()` are zero-allocation singletons.
- `TZ::parseOffset(str, outMins)` strictly parses `Z`, `UTC`, `±HHMM`, and `±HHMMSS`.

### `RRule` & `RRuleIter`

Standalone recurrence rule evaluation:

```cpp
uICAL::DateTime start("20200229T100000Z");
uICAL::RRule_ptr rr;
if (uICAL::RRule::parse("FREQ=YEARLY;COUNT=5", start, rr, uICAL::InvalidDateMode::BACKWARD)) {
    uICAL::RRuleIter it(rr, uICAL::DateTime("20260101T000000Z"), uICAL::DateTime("20301231T235959Z"));
    while (it.next()) {
        std::cout << it.now().as_str() << "\n";
    }
}
```

---

## Embedded / ESP32 Best Practices

1. **Always use `collectUpcoming()` or `forEachOccurrence()`** instead of `Calendar::load()`. A personal Google Calendar with 15 years of history (~600 events, 14,000+ lines) requires only **~2–4 KB** of working RAM when streamed vs hundreds of KB if materialized.
2. **Use `http.useHTTP10(true)` and `http.setReuse(false)`** with ESP32 `HTTPClient` so the stream delivers raw body bytes without HTTP/1.1 chunked encoding headers.
3. **Pass `Client&` (i.e. `https.getStream()`) to `istream_Stream`** and set `opts.requireEndCalendar = true` so truncated downloads are detected rather than silently treated as empty calendars.
4. **Allocate your PSRAM buffer before constructing `WiFiClientSecure`** to avoid TLS heap fragmentation, and destroy `WiFiClientSecure` / `HTTPClient` before writing caches to LittleFS/SPIFFS.
5. **Ensure NTP time is synced** (`time(nullptr) >= 1700000000`) before constructing `windowBegin` / `windowEnd`.

---

## Logging & Configuration Macros

| Macro | Default | Description |
| :--- | :--- | :--- |
| `UICAL_LOG_LEVEL` | `0` (off) | `1`=ERROR, `2`=WARNING, `3`=INFO, `4`=DEBUG, `5`=TRACE. |
| `UICAL_LOG_HANDLER` | `Serial.println` / `std::cout` | Custom function name `void myLogger(const char* msg)` for log routing. |
| `UICAL_NO_EXCEPTIONS` | Auto-detected | Force-disable `throw` statements for `-fno-exceptions` builds. |

---

## Building & Testing

### C++ Unit Tests (Catch2)
```bash
make test-cpp
```

### Memory Leak Check (Valgrind)
```bash
make memory
```

### Python Extension Module
```bash
make test-python
```

---

## License

MIT License — see [LICENSE](LICENSE).

/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_types_h
#define uical_types_h

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>

#include "uICAL/string.h"

namespace uICAL {
    using seconds_t = int64_t;

    /**
     * Invalid date handling mode per RFC 5545 / RFC 7529.
     *
     * When a recurrence rule generates an invalid date (e.g., Feb 30, or Feb 29
     * in a non-leap year):
     * - SKIP:     Invalid dates are omitted entirely (RFC 5545 compliant, default).
     * - BACKWARD: Invalid dates move backward to the nearest valid date (RFC 7529).
     */
    enum class InvalidDateMode {
        SKIP,
        BACKWARD,
    };

    // Global default for invalid date handling (backwards-compatible with v0.0.5;
    // can be overridden per-call via ParseOptions::invalidDateMode or RRule).
    InvalidDateMode getInvalidDateMode();
    void setInvalidDateMode(InvalidDateMode mode);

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

    struct Status {
        ErrorCode code;
        string message;

        Status() : code(ErrorCode::OK), message() {}
        Status(ErrorCode c, const string& msg) : code(c), message(msg) {}

        bool ok() const { return code == ErrorCode::OK; }
        explicit operator bool() const { return ok(); }

        static Status OK() { return Status(); }
        static Status error(ErrorCode c, const string& msg) { return Status(c, msg); }
    };

    struct ParseOptions {
        size_t maxLineLength = 512;
        size_t maxComponentDepth = 8;
        bool skipMalformedEvents = true;
        bool ignoreUnknownTZID = true;
        bool skipCancelledEvents = true;
        bool handleRecurrenceOverrides = true;
        bool unescapeText = true;
        bool requireEndCalendar = false;
        InvalidDateMode invalidDateMode;
        uint32_t maxRRuleIterations = 10000;
        std::function<void()> yieldCallback;

        ParseOptions() : invalidDateMode(getInvalidDateMode()) {}

        // Strict defaults matching legacy v0.0.5 behavior (do not silently skip malformed events)
        static ParseOptions legacy() {
            ParseOptions opts;
            opts.skipMalformedEvents = false;
            opts.ignoreUnknownTZID = false;
            return opts;
        }

        // Lenient defaults suited for real-world feeds on embedded devices
        static ParseOptions lenient() {
            ParseOptions opts;
            opts.skipMalformedEvents = true;
            opts.ignoreUnknownTZID = true;
            return opts;
        }
    };

    template<typename T, typename... Args>
    inline std::shared_ptr<T> new_ptr(Args&&... args) {
        return std::make_shared<T>(std::forward<Args>(args)...);
    }

    #define UICAL_PTR(T) \
        class T; \
        using T##_ptr = std::shared_ptr<T>;

    UICAL_PTR(Calendar)
    UICAL_PTR(CalendarIter)
    UICAL_PTR(CalendarEntry)
    UICAL_PTR(Cascade)
    UICAL_PTR(Counter)
    UICAL_PTR(DateTime)
    UICAL_PTR(RRule)
    UICAL_PTR(RRuleIter)
    UICAL_PTR(TZ)
    UICAL_PTR(TZMap)
    UICAL_PTR(VEvent)
    UICAL_PTR(VEventIter)
    UICAL_PTR(VLine)
    UICAL_PTR(VObject)

    #undef UICAL_PTR
}

#include "uICAL/stream.h"

#endif

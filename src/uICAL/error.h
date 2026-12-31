/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_error_h
#define uical_error_h

#include <exception>
#include "uICAL/types.h"

namespace uICAL {
    class Error : public std::exception {
        public:
            Error(ErrorCode c, const string& m)
            : _code(c)
            , message(m)
            {}

            virtual ~Error() noexcept override = default;

            const char* what() const noexcept override {
                return this->message.c_str();
            }

            ErrorCode code() const noexcept {
                return this->_code;
            }

            ErrorCode _code;
            string message;
    };

    class ParseError : public Error {
        public:
            explicit ParseError(const string& m)
            : Error(ErrorCode::PARSE_ERROR, string("ParseError: ") + m) {}
    };

    class ValueError : public Error {
        public:
            explicit ValueError(const string& m)
            : Error(ErrorCode::VALUE_ERROR, string("ValueError: ") + m) {}
    };

    class NotImplementedError : public Error {
        public:
            explicit NotImplementedError(const string& m)
            : Error(ErrorCode::NOT_IMPLEMENTED, string("NotImplementedError: ") + m) {}
    };

    class ImplementationError : public Error {
        public:
            explicit ImplementationError(const string& m)
            : Error(ErrorCode::IMPLEMENTATION_ERROR, string("ImplementationError: ") + m) {}
    };

    class ICalError : public Error {
        public:
            explicit ICalError(const string& m)
            : Error(ErrorCode::ICAL_ERROR, string("ICalError: ") + m) {}
    };

    class RecurrenceError : public Error {
        public:
            explicit RecurrenceError(const string& m)
            : Error(ErrorCode::RECURRENCE_ERROR, string("RecurrenceError: ") + m) {}
    };

    class TZAwarenessConflictError : public Error {
        public:
            explicit TZAwarenessConflictError(const string& m)
            : Error(ErrorCode::TZ_CONFLICT_ERROR, string("TZAwarenessConflictError: ") + m) {}
    };

    #if defined(UICAL_NO_EXCEPTIONS) || (!defined(__cpp_exceptions) && !defined(__EXCEPTIONS) && !defined(_CPPUNWIND))
        #define UICAL_EXCEPTIONS_ENABLED 0
    #else
        #define UICAL_EXCEPTIONS_ENABLED 1
    #endif
}
#endif

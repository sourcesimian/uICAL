/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_string_h
#define uical_string_h

#include <cstddef>
#include <cstdio>
#include <functional>
#include <utility>

#ifdef ARDUINO
    #include <Arduino.h>
#else
    #include <cstdlib>
    #include <cstring>
    #include <string>
    #include <sstream>
    #include <iostream>
#endif

namespace uICAL {
    class istream;

    extern const char* endl;
    extern const char* fmt_04d;
    extern const char* fmt_02d;

    #ifdef ARDUINO

        class string : public String {
            public:
                using size_t = std::size_t;
                static const size_t npos = static_cast<size_t>(-1);

                static const string& none();

                string() : String() {}
                string(const String& b) : String(b) {}
                string(String&& b) : String(std::move(b)) {}
                string(const char* st) : String(st ? st : "") {}
                string(const char* st, size_t len) : String() {
                    if (st && len > 0) {
                        String::concat(st, len);
                    }
                }
                string(const StringSumHelper& ssh) : String(ssh) {}
                string(const string&) = default;
                string(string&&) = default;
                string& operator=(const string&) = default;
                string& operator=(string&&) = default;

                string substr(size_t from) const {
                    if (from >= String::length()) return string();
                    return string(String::substring(from));
                }
                string substr(size_t from, size_t len) const {
                    size_t total = String::length();
                    if (from >= total || len == 0) return string();
                    size_t end = (len > total - from) ? total : (from + len);
                    return string(String::substring(from, end));
                }

                bool empty() const { return String::length() == 0; }
                size_t find(const char* val, size_t pos = 0) const {
                    int idx = String::indexOf(val, pos);
                    return idx < 0 ? npos : static_cast<size_t>(idx);
                }
                size_t find(char ch, size_t pos = 0) const {
                    int idx = String::indexOf(ch, pos);
                    return idx < 0 ? npos : static_cast<size_t>(idx);
                }
                char at(size_t pos) const { return String::charAt(pos); }
                void clear() { String::remove(0); }
                void reserve_cap(size_t n) { String::reserve(n); }
                void append_raw(const char* data, size_t len) {
                    if (data && len > 0) {
                        String::concat(data, len);
                    }
                }

                template<typename... Args>
                static string fmt(const char* fmtStr, Args... args) {
                    char buf[64];
                    int n = snprintf(buf, sizeof(buf), fmtStr, args...);
                    if (n < 0 || static_cast<std::size_t>(n) >= sizeof(buf)) {
                        throw_implementationError("string::format buffer overflow");
                        return string();
                    }
                    return string(buf, static_cast<size_t>(n));
                }

                int as_int() const;
                bool parse_int(int& out) const;
                void rtrim();
                void rtrim_crlf();
                string to_upper() const;
                bool equals_icase(const char* other) const;
                bool equals_icase(const string& other) const;
                string unescape_ical() const;
                bool readfrom(istream& istm, char delim, size_t maxLen = 0);
                void tokenize(char delim, std::function<void (const string&)> cb) const;

            protected:
                static void throw_implementationError(const char* msg);
        };

    #else

        class string : public std::string {
            public:
                static const string& none();

                string() : std::string() {}
                string(const std::string& b) : std::string(b) {}
                string(std::string&& b) : std::string(std::move(b)) {}
                string(const char* st) : std::string(st ? st : "") {}
                string(const char* st, size_t len) : std::string(st ? st : "", st ? len : 0) {}
                string(const std::ostringstream& sst) : std::string(sst.str()) {}
                string(const string&) = default;
                string(string&&) = default;
                string& operator=(const string&) = default;
                string& operator=(string&&) = default;

                string substr(size_t from) const {
                    if (from >= std::string::length()) return string();
                    return string(std::string::substr(from));
                }
                string substr(size_t from, size_t len) const {
                    if (from >= std::string::length() || len == 0) return string();
                    return string(std::string::substr(from, len));
                }

                void reserve_cap(size_t n) { std::string::reserve(n); }
                void append_raw(const char* data, size_t len) {
                    if (data && len > 0) {
                        std::string::append(data, len);
                    }
                }

                template<typename... Args>
                static string fmt(const char* fmtStr, Args... args) {
                    char buf[64];
                    int n = snprintf(buf, sizeof(buf), fmtStr, args...);
                    if (n < 0 || static_cast<std::size_t>(n) >= sizeof(buf)) {
                        throw_implementationError("string::format buffer overflow");
                        return string();
                    }
                    return string(buf, static_cast<size_t>(n));
                }

                int as_int() const;
                bool parse_int(int& out) const;
                void rtrim();
                void rtrim_crlf();
                string to_upper() const;
                bool equals_icase(const char* other) const;
                bool equals_icase(const string& other) const;
                string unescape_ical() const;
                bool readfrom(istream& is, char delim, size_t maxLen = 0);
                void tokenize(char delim, std::function<void (const string&)> cb) const;

            protected:
                static void throw_implementationError(const char* msg);
        };

    #endif
}
#endif

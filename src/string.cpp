/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/stream.h"
#include "uICAL/string.h"

namespace uICAL {
    const char* endl = "\n";
    const char* fmt_04d = "%04d";
    const char* fmt_02d = "%02d";

    const string& string::none() {
        static const string EMPTY;
        return EMPTY;
    }

    void string::tokenize(char delim, std::function<void (const string&)> cb) const {
        if (this->empty()) {
            return;
        }

        size_t cursor = 0;
        while (true) {
            size_t index = this->find(delim, cursor);
            if (index == npos) {
                cb(this->substr(cursor));
                return;
            }
            cb(this->substr(cursor, index - cursor));
            cursor = index + 1;
        }
    }

    bool string::readfrom(istream& istm, char delim, size_t maxLen) {
        return istm.readuntil(*this, delim, maxLen);
    }

    void string::throw_implementationError(const char* msg) {
        #if UICAL_EXCEPTIONS_ENABLED
            throw ImplementationError(msg);
        #else
            (void)msg;
        #endif
    }

    bool string::parse_int(int& out) const {
        const char* p = this->c_str();
        if (!p || *p == '\0') {
            return false;
        }
        bool neg = false;
        if (*p == '-') {
            neg = true;
            ++p;
        } else if (*p == '+') {
            ++p;
        }
        if (*p < '0' || *p > '9') {
            return false;
        }
        int64_t val = 0;
        while (*p != '\0') {
            if (*p < '0' || *p > '9') {
                return false;
            }
            val = val * 10 + (*p - '0');
            if (val > 2147483648LL) {
                return false;
            }
            ++p;
        }
        if (neg) {
            val = -val;
        }
        if (val < std::numeric_limits<int>::min() || val > std::numeric_limits<int>::max()) {
            return false;
        }
        out = static_cast<int>(val);
        return true;
    }

    string string::to_upper() const {
        string out;
        const size_t len = this->length();
        out.reserve_cap(len);
        const char* p = this->c_str();
        for (size_t i = 0; i < len; ++i) {
            unsigned char c = static_cast<unsigned char>(p[i]);
            char uc = (c >= 'a' && c <= 'z') ? static_cast<char>(c - ('a' - 'A')) : static_cast<char>(c);
            out.append_raw(&uc, 1);
        }
        return out;
    }

    bool string::equals_icase(const char* other) const {
        if (!other) return this->empty();
        const char* a = this->c_str();
        while (*a && *other) {
            unsigned char ca = static_cast<unsigned char>(*a);
            unsigned char cb = static_cast<unsigned char>(*other);
            if (ca >= 'a' && ca <= 'z') ca = static_cast<unsigned char>(ca - ('a' - 'A'));
            if (cb >= 'a' && cb <= 'z') cb = static_cast<unsigned char>(cb - ('a' - 'A'));
            if (ca != cb) return false;
            ++a;
            ++other;
        }
        return *a == '\0' && *other == '\0';
    }

    bool string::equals_icase(const string& other) const {
        if (this->length() != other.length()) return false;
        return this->equals_icase(other.c_str());
    }

    string string::unescape_ical() const {
        const size_t len = this->length();
        const char* p = this->c_str();
        string out;
        out.reserve_cap(len);
        for (size_t i = 0; i < len; ++i) {
            if (p[i] == '\\' && i + 1 < len) {
                char next = p[++i];
                if (next == 'n' || next == 'N') {
                    char nl = '\n';
                    out.append_raw(&nl, 1);
                } else if (next == ',' || next == ';' || next == '\\') {
                    out.append_raw(&next, 1);
                } else {
                    char bs = '\\';
                    out.append_raw(&bs, 1);
                    out.append_raw(&next, 1);
                }
            } else {
                out.append_raw(&p[i], 1);
            }
        }
        return out;
    }

    #ifdef ARDUINO

        int string::as_int() const {
            return this->toInt();
        }

        void string::rtrim() {
            while (!this->empty()) {
                unsigned char c = static_cast<unsigned char>(this->charAt(this->length() - 1));
                if (!std::isspace(c)) break;
                this->remove(this->length() - 1);
            }
        }

        void string::rtrim_crlf() {
            while (!this->empty()) {
                char c = this->charAt(this->length() - 1);
                if (c != '\r' && c != '\n') break;
                this->remove(this->length() - 1);
            }
        }

    #else

        int string::as_int() const {
            return std::atoi(this->c_str());
        }

        void string::rtrim() {
            while (!this->empty()) {
                unsigned char c = static_cast<unsigned char>(this->back());
                if (!std::isspace(c)) break;
                this->pop_back();
            }
        }

        void string::rtrim_crlf() {
            while (!this->empty()) {
                char c = this->back();
                if (c != '\r' && c != '\n') break;
                this->pop_back();
            }
        }

    #endif
}

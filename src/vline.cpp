/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/util.h"
#include "uICAL/logging.h"
#include "uICAL/vline.h"

namespace uICAL {
    namespace {
        string toUpperSlice(const char* data, size_t len) {
            string out;
            out.reserve_cap(len);
            for (size_t i = 0; i < len; ++i) {
                unsigned char c = static_cast<unsigned char>(data[i]);
                char uc = (c >= 'a' && c <= 'z') ? static_cast<char>(c - ('a' - 'A')) : static_cast<char>(c);
                out.append_raw(&uc, 1);
            }
            return out;
        }
    }

    VLine::VLine(const string& line) {
        string err;
        if (!VLine::parse(line, *this, &err)) {
            log_error("%s", err.c_str());
            #if UICAL_EXCEPTIONS_ENABLED
                throw ParseError(err);
            #endif
        }
    }

    bool VLine::parse(const string& line, VLine& out, string* errorMsg) {
        return VLine::parse(line.c_str(), line.length(), out, errorMsg);
    }

    bool VLine::parse(const char* data, size_t len, VLine& out, string* errorMsg) {
        out.name.clear();
        out.value.clear();
        out.params.clear();

        if (!data || len == 0) {
            if (errorMsg) *errorMsg = "VLINE is empty";
            return false;
        }

        // Scan for first unquoted ';' and first unquoted ':' per RFC 5545 §3.1
        bool inQuotes = false;
        size_t colon = string::npos;
        size_t firstSemi = string::npos;

        for (size_t i = 0; i < len; ++i) {
            char c = data[i];
            if (c == '"') {
                inQuotes = !inQuotes;
            } else if (!inQuotes) {
                if (c == ';' && firstSemi == string::npos) {
                    firstSemi = i;
                } else if (c == ':') {
                    colon = i;
                    break;
                }
            }
        }

        if (colon == string::npos) {
            if (errorMsg) {
                *errorMsg = string("VLINE does not have a ':' \"") + string(data, len) + "\"";
            }
            return false;
        }

        if (firstSemi != string::npos && firstSemi < colon) {
            out.name = toUpperSlice(data, firstSemi);
            if (!out.readParams(data + firstSemi + 1, colon - firstSemi - 1, errorMsg)) {
                return false;
            }
        } else {
            out.name = toUpperSlice(data, colon);
        }

        if (out.name.empty()) {
            if (errorMsg) *errorMsg = "VLINE has empty property name";
            return false;
        }

        out.value = string(data + colon + 1, len - colon - 1);
        return true;
    }

    bool VLine::readParams(const char* data, size_t len, string* errorMsg) {
        size_t start = 0;
        bool inQuotes = false;

        for (size_t i = 0; i <= len; ++i) {
            if (i < len && data[i] == '"') {
                inQuotes = !inQuotes;
                continue;
            }
            if (i == len || (!inQuotes && data[i] == ';')) {
                size_t segLen = i - start;
                if (segLen > 0) {
                    const char* seg = data + start;
                    // Find '=' outside quotes
                    size_t eq = string::npos;
                    for (size_t j = 0; j < segLen; ++j) {
                        if (seg[j] == '=') {
                            eq = j;
                            break;
                        }
                    }
                    if (eq == string::npos || eq == 0) {
                        if (errorMsg) {
                            *errorMsg = string("Bad param: ") + string(seg, segLen);
                        }
                        return false;
                    }
                    string pName = toUpperSlice(seg, eq);
                    const char* vStart = seg + eq + 1;
                    size_t vLen = segLen - eq - 1;
                    // Strip surrounding RFC 5545 double quotes on parameter value
                    if (vLen >= 2 && vStart[0] == '"' && vStart[vLen - 1] == '"') {
                        ++vStart;
                        vLen -= 2;
                    }
                    this->params[pName] = string(vStart, vLen);
                }
                start = i + 1;
            }
        }
        return true;
    }

    string VLine::getParam(const string& key) const {
        auto it = this->params.find(key.to_upper());
        if (it != this->params.end()) {
            return it->second;
        }
        return string();
    }

    bool VLine::hasParam(const string& key) const {
        return this->params.find(key.to_upper()) != this->params.end();
    }

    void VLine::str(ostream& out) const {
        out << this->name;
        for (const auto& kv : this->params) {
            out << ";" << kv.first << "=" << kv.second;
        }
        out << ":" << this->value;
    }
}

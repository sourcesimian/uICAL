/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/error.h"
#include "uICAL/util.h"
#include "uICAL/logging.h"
#include "uICAL/vline.h"
#include "uICAL/vlinestream.h"

namespace uICAL {
    VLineStream::VLineStream(istream& ical, size_t maxLineLength)
    : VLineStream(ical, maxLineLength, nullptr)
    {}

    VLineStream::VLineStream(istream& ical, size_t maxLineLength, filter_t filter)
    : ical(ical)
    , maxLineLen(maxLineLength >= 64 ? maxLineLength : 64)
    , filter(std::move(filter))
    , lineBuf(this->maxLineLen + 1, '\0')
    , nextBuf(this->maxLineLen + 1, '\0')
    , nextLen(0)
    , haveBuffered(false)
    , sawEndCalendar_(false)
    , linesRead_(0)
    , currentLine(nullptr)
    , repeat(false)
    {}

    void VLineStream::setFilter(filter_t f) {
        this->filter = std::move(f);
    }

    void VLineStream::repeatLine() {
        this->repeat = true;
    }

    bool VLineStream::iequalsRaw(const char* a, size_t aLen, const char* b) {
        size_t i = 0;
        for (; i < aLen && b[i] != '\0'; ++i) {
            unsigned char ca = static_cast<unsigned char>(a[i]);
            unsigned char cb = static_cast<unsigned char>(b[i]);
            if (ca >= 'a' && ca <= 'z') ca = static_cast<unsigned char>(ca - ('a' - 'A'));
            if (cb >= 'a' && cb <= 'z') cb = static_cast<unsigned char>(cb - ('a' - 'A'));
            if (ca != cb) return false;
        }
        return i == aLen && b[i] == '\0';
    }

    bool VLineStream::isEndCalendarLine(const char* line, size_t len) {
        return iequalsRaw(line, len, "END:VCALENDAR");
    }

    size_t VLineStream::extractPropNameLen(const char* line, size_t len) {
        for (size_t i = 0; i < len; ++i) {
            if (line[i] == ':' || line[i] == ';') {
                return i;
            }
        }
        return len;
    }

    bool VLineStream::next(VLine_ptr& outLine, Status& status) {
        status = Status::OK();
        if (this->repeat && this->currentLine != nullptr) {
            this->repeat = false;
            outLine = this->currentLine;
            return true;
        }

        if (this->sawEndCalendar_) {
            this->currentLine = nullptr;
            outLine = nullptr;
            return false;
        }

        while (true) {
            size_t lineLen = 0;
            if (this->haveBuffered) {
                std::memcpy(this->lineBuf.data(), this->nextBuf.data(), this->nextLen + 1);
                lineLen = this->nextLen;
                this->haveBuffered = false;
            } else {
                if (!this->ical.readLine(this->lineBuf.data(), this->lineBuf.size(), &lineLen)) {
                    this->currentLine = nullptr;
                    outLine = nullptr;
                    return false;
                }
                ++this->linesRead_;
            }

            // Skip blank lines cleanly
            if (lineLen == 0) {
                continue;
            }

            // Stop BEFORE peeking past END:VCALENDAR so TLS streams do not hit EOF (-76) or timeout
            if (isEndCalendarLine(this->lineBuf.data(), lineLen)) {
                this->sawEndCalendar_ = true;
                auto parsed = new_ptr<VLine>();
                string err;
                if (!VLine::parse(this->lineBuf.data(), lineLen, *parsed, &err)) {
                    status = Status::error(ErrorCode::PARSE_ERROR, err);
                    outLine = nullptr;
                    return false;
                }
                this->currentLine = parsed;
                outLine = parsed;
                return true;
            }

            // Decide whether to unfold and keep BEFORE allocating or appending continuation lines
            size_t propLen = extractPropNameLen(this->lineBuf.data(), lineLen);
            bool isStructural = iequalsRaw(this->lineBuf.data(), propLen, "BEGIN") ||
                                iequalsRaw(this->lineBuf.data(), propLen, "END");
            bool keep = isStructural || !this->filter || this->filter(this->lineBuf.data(), propLen);

            // RFC 5545 §3.1 unfolding via 1-line lookahead (strictly SPACE 0x20 or HTAB 0x09)
            while (true) {
                size_t nLen = 0;
                if (!this->ical.readLine(this->nextBuf.data(), this->nextBuf.size(), &nLen)) {
                    break;
                }
                ++this->linesRead_;
                if (nLen > 0 && (this->nextBuf[0] == ' ' || this->nextBuf[0] == '\t')) {
                    if (keep && nLen > 1 && lineLen < this->maxLineLen) {
                        size_t avail = this->maxLineLen - lineLen;
                        size_t copyLen = (nLen - 1 < avail) ? (nLen - 1) : avail;
                        std::memcpy(this->lineBuf.data() + lineLen, this->nextBuf.data() + 1, copyLen);
                        lineLen += copyLen;
                        this->lineBuf[lineLen] = '\0';
                    }
                    // If !keep, continuation line is discarded in O(1) with zero heap allocations
                } else {
                    this->nextLen = nLen;
                    this->haveBuffered = true;
                    break;
                }
            }

            if (!keep) {
                continue;
            }

            auto parsed = new_ptr<VLine>();
            string err;
            if (!VLine::parse(this->lineBuf.data(), lineLen, *parsed, &err)) {
                log_error("%s", err.c_str());
                status = Status::error(ErrorCode::PARSE_ERROR, err);
                this->currentLine = nullptr;
                outLine = nullptr;
                return false;
            }

            this->currentLine = parsed;
            outLine = parsed;
            return true;
        }
    }

    const VLine_ptr VLineStream::next() {
        VLine_ptr line;
        Status st;
        if (!this->next(line, st)) {
            if (!st.ok()) {
                #if UICAL_EXCEPTIONS_ENABLED
                    throw ParseError(st.message);
                #endif
            }
            return nullptr;
        }
        return line;
    }
}

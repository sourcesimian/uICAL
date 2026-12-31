/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#include "uICAL/cppstl.h"
#include "uICAL/types.h"
#include "uICAL/stream.h"
#include "uICAL/string.h"

#if defined(ARDUINO) && (defined(ESP32) || defined(ARDUINO_ARCH_ESP32))
    #include <freertos/FreeRTOS.h>
    #include <freertos/task.h>
#endif

namespace uICAL {
    // -------------------------------------------------------------------------
    // ostream (single contiguous buffer)
    // -------------------------------------------------------------------------
    ostream::ostream() {
        this->buffer.reserve_cap(64);
    }

    ostream& ostream::operator <<(const ostream& stm) {
        this->buffer += stm.buffer;
        return *this;
    }

    ostream& ostream::operator <<(const char* st) {
        if (st) {
            this->buffer += st;
        }
        return *this;
    }

    ostream& ostream::operator <<(const string& st) {
        this->buffer += st;
        return *this;
    }

    ostream& ostream::operator <<(char ch) {
        this->buffer.append_raw(&ch, 1);
        return *this;
    }

    ostream& ostream::operator <<(int i) {
        char tmp[24];
        int n = std::snprintf(tmp, sizeof(tmp), "%d", i);
        if (n > 0) this->buffer.append_raw(tmp, static_cast<size_t>(n));
        return *this;
    }

    ostream& ostream::operator <<(unsigned int i) {
        char tmp[24];
        int n = std::snprintf(tmp, sizeof(tmp), "%u", i);
        if (n > 0) this->buffer.append_raw(tmp, static_cast<size_t>(n));
        return *this;
    }

    ostream& ostream::operator <<(long long int i) {
        char tmp[32];
        int n = std::snprintf(tmp, sizeof(tmp), "%lld", i);
        if (n > 0) this->buffer.append_raw(tmp, static_cast<size_t>(n));
        return *this;
    }

    ostream::operator string() const {
        return this->buffer;
    }

    bool ostream::empty() const {
        return this->buffer.empty();
    }

    void ostream::clear() {
        this->buffer.clear();
    }

    string ostream::str() const {
        return this->buffer;
    }

    // -------------------------------------------------------------------------
    // istream default readLine & readuntil (backwards-compatible with custom streams)
    // -------------------------------------------------------------------------
    bool istream::readLine(char* out, size_t cap, size_t* outLen, bool* truncated) {
        if (!out || cap < 2) {
            if (outLen) *outLen = 0;
            if (truncated) *truncated = false;
            return false;
        }
        if (truncated) *truncated = false;
        size_t w = 0;
        bool sawAny = false;
        while (true) {
            int ch = this->get();
            if (ch < 0) {
                break;
            }
            sawAny = true;
            if (ch == '\r') {
                continue;
            }
            if (ch == '\n') {
                out[w] = '\0';
                if (outLen) *outLen = w;
                return true;
            }
            if (w + 1 < cap) {
                out[w++] = static_cast<char>(ch);
            } else if (truncated) {
                *truncated = true;
            }
        }
        out[w] = '\0';
        if (outLen) *outLen = w;
        return sawAny;
    }

    bool istream::readuntil(string& st, char delim, size_t maxLen) {
        st.clear();
        bool sawAny = false;
        while (true) {
            int ch = this->get();
            if (ch < 0) {
                return sawAny;
            }
            sawAny = true;
            if (ch == static_cast<unsigned char>(delim)) {
                return true;
            }
            if (maxLen == 0 || st.length() < maxLen) {
                char c = static_cast<char>(ch);
                st.append_raw(&c, 1);
            }
        }
    }

    // -------------------------------------------------------------------------
    // istream_cstr
    // -------------------------------------------------------------------------
    istream_cstr::istream_cstr(const char* data)
    : data(data ? data : "")
    , len(data ? std::strlen(data) : 0)
    , pos(0)
    {}

    istream_cstr::istream_cstr(const char* data, size_t length)
    : data(data ? data : "")
    , len(data ? length : 0)
    , pos(0)
    {}

    int istream_cstr::peek() {
        if (this->pos >= this->len) return -1;
        return static_cast<unsigned char>(this->data[this->pos]);
    }

    int istream_cstr::get() {
        if (this->pos >= this->len) return -1;
        return static_cast<unsigned char>(this->data[this->pos++]);
    }

    bool istream_cstr::readLine(char* out, size_t cap, size_t* outLen, bool* truncated) {
        if (!out || cap < 2) return false;
        if (truncated) *truncated = false;
        if (this->pos >= this->len) {
            out[0] = '\0';
            if (outLen) *outLen = 0;
            return false;
        }
        size_t w = 0;
        while (this->pos < this->len) {
            char c = this->data[this->pos++];
            if (c == '\r') continue;
            if (c == '\n') {
                out[w] = '\0';
                if (outLen) *outLen = w;
                return true;
            }
            if (w + 1 < cap) {
                out[w++] = c;
            } else if (truncated) {
                *truncated = true;
            }
        }
        out[w] = '\0';
        if (outLen) *outLen = w;
        return true;
    }

    #ifdef ARDUINO

        namespace {
            inline void arduinoYield(uint32_t ticks) {
                #if defined(ESP32) || defined(ARDUINO_ARCH_ESP32)
                    vTaskDelay(ticks);
                #else
                    (void)ticks;
                    yield();
                #endif
            }
        }

        istream_Stream::istream_Stream(Stream& stm, uint32_t timeoutMs,
                                       uint8_t* externalBuf, size_t externalBufSize)
        : stm(stm)
        , client(nullptr)
        , buf((externalBuf && externalBufSize > 0) ? externalBuf : inlineBuf)
        , bufCap((externalBuf && externalBufSize > 0) ? externalBufSize : kDefaultBufSize)
        , pos(0)
        , len(0)
        , timeoutMs(timeoutMs)
        , bytesRead_(0)
        , lastYieldMs(millis())
        , timedOut_(false)
        , eof_(false)
        {}

        istream_Stream::istream_Stream(Client& clientRef, uint32_t timeoutMs,
                                       uint8_t* externalBuf, size_t externalBufSize)
        : stm(clientRef)
        , client(&clientRef)
        , buf((externalBuf && externalBufSize > 0) ? externalBuf : inlineBuf)
        , bufCap((externalBuf && externalBufSize > 0) ? externalBufSize : kDefaultBufSize)
        , pos(0)
        , len(0)
        , timeoutMs(timeoutMs)
        , bytesRead_(0)
        , lastYieldMs(millis())
        , timedOut_(false)
        , eof_(false)
        {}

        bool istream_Stream::refill() {
            if (this->eof_) return false;
            uint32_t waitStartMs = millis();

            while (true) {
                int avail = this->stm.available();
                if (avail > 0) {
                    size_t want = static_cast<size_t>(avail) < this->bufCap
                                      ? static_cast<size_t>(avail)
                                      : this->bufCap;
                    int got = this->stm.readBytes(reinterpret_cast<char*>(this->buf), want);
                    if (got <= 0) {
                        this->eof_ = true;
                        return false;
                    }
                    this->pos = 0;
                    this->len = static_cast<size_t>(got);
                    this->bytesRead_ += static_cast<uint32_t>(got);

                    uint32_t nowMs = millis();
                    if (nowMs - this->lastYieldMs >= 16u) {
                        this->lastYieldMs = nowMs;
                        arduinoYield(1);
                    }
                    return true;
                }

                if (this->client && !this->client->connected()) {
                    // Check one last time in case bytes arrived just before close
                    if (this->stm.available() > 0) continue;
                    this->eof_ = true;
                    return false;
                }

                uint32_t nowMs = millis();
                if (nowMs - waitStartMs >= this->timeoutMs) {
                    this->timedOut_ = true;
                    this->eof_ = true;
                    return false;
                }

                this->lastYieldMs = nowMs;
                arduinoYield(2);
            }
        }

        int istream_Stream::peek() {
            if (this->pos < this->len) {
                return this->buf[this->pos];
            }
            if (!this->refill()) return -1;
            return this->buf[this->pos];
        }

        int istream_Stream::get() {
            if (this->pos < this->len) {
                return this->buf[this->pos++];
            }
            if (!this->refill()) return -1;
            return this->buf[this->pos++];
        }

        bool istream_Stream::readLine(char* out, size_t cap, size_t* outLen, bool* truncated) {
            if (!out || cap < 2) return false;
            if (truncated) *truncated = false;

            size_t w = 0;
            bool sawAnyByte = false;

            while (true) {
                if (this->pos >= this->len) {
                    if (!this->refill()) {
                        out[w] = '\0';
                        if (outLen) *outLen = w;
                        return sawAnyByte;
                    }
                }

                char c = static_cast<char>(this->buf[this->pos++]);
                sawAnyByte = true;
                if (c == '\r') continue;
                if (c == '\n') {
                    out[w] = '\0';
                    if (outLen) *outLen = w;
                    return true;
                }
                if (w + 1 < cap) {
                    out[w++] = c;
                } else if (truncated) {
                    *truncated = true;
                }
            }
        }

        // ---------------------------------------------------------------------
        // istream_String
        // ---------------------------------------------------------------------
        istream_String::istream_String(const String& st)
        : st(st)
        , pos(0)
        {}

        int istream_String::peek() {
            if (this->pos >= this->st.length()) return -1;
            return static_cast<unsigned char>(this->st.charAt(this->pos));
        }

        int istream_String::get() {
            if (this->pos >= this->st.length()) return -1;
            return static_cast<unsigned char>(this->st.charAt(this->pos++));
        }

        bool istream_String::readLine(char* out, size_t cap, size_t* outLen, bool* truncated) {
            if (!out || cap < 2) return false;
            if (truncated) *truncated = false;
            const size_t total = this->st.length();
            if (this->pos >= total) {
                out[0] = '\0';
                if (outLen) *outLen = 0;
                return false;
            }
            size_t w = 0;
            while (this->pos < total) {
                char c = this->st.charAt(this->pos++);
                if (c == '\r') continue;
                if (c == '\n') {
                    out[w] = '\0';
                    if (outLen) *outLen = w;
                    return true;
                }
                if (w + 1 < cap) {
                    out[w++] = c;
                } else if (truncated) {
                    *truncated = true;
                }
            }
            out[w] = '\0';
            if (outLen) *outLen = w;
            return true;
        }

    #else

        istream_stl::istream_stl(std::istream& istm)
        : istm(istm)
        , bytesRead_(0)
        {}

        int istream_stl::peek() {
            int ch = this->istm.peek();
            return (ch == std::char_traits<char>::eof()) ? -1 : ch;
        }

        int istream_stl::get() {
            int ch = this->istm.get();
            if (ch == std::char_traits<char>::eof()) return -1;
            ++this->bytesRead_;
            return ch;
        }

        bool istream_stl::readLine(char* out, size_t cap, size_t* outLen, bool* truncated) {
            if (!out || cap < 2) return false;
            if (truncated) *truncated = false;

            size_t w = 0;
            bool sawAnyByte = false;
            while (true) {
                int ch = this->istm.get();
                if (ch == std::char_traits<char>::eof()) {
                    out[w] = '\0';
                    if (outLen) *outLen = w;
                    return sawAnyByte;
                }
                ++this->bytesRead_;
                sawAnyByte = true;
                char c = static_cast<char>(ch);
                if (c == '\r') continue;
                if (c == '\n') {
                    out[w] = '\0';
                    if (outLen) *outLen = w;
                    return true;
                }
                if (w + 1 < cap) {
                    out[w++] = c;
                } else if (truncated) {
                    *truncated = true;
                }
            }
        }

    #endif
}

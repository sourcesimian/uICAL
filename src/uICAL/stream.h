/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_stream_h
#define uical_stream_h

#include <cstddef>
#include <cstdint>
#include "uICAL/string.h"

#ifdef ARDUINO
    #include <WString.h>
    #include <Stream.h>
    #include <Client.h>
#else
    #include <istream>
#endif

namespace uICAL {
    class ostream {
        public:
            ostream();

            ostream& operator <<(const ostream& stm);
            ostream& operator <<(const char* st);
            ostream& operator <<(const string& st);
            ostream& operator <<(char ch);
            ostream& operator <<(int i);
            ostream& operator <<(unsigned int i);
            ostream& operator <<(long long int i);

            operator string() const;

            bool empty() const;
            void clear();

            string str() const;

        protected:
            string buffer;
    };

    class istream {
        public:
            virtual ~istream() = default;

            // Returns next byte [0..255] or -1 on EOF/error.
            virtual int peek() { return -1; }
            virtual int get() = 0;

            // Reads one line stripped of trailing CR/LF into `out` (capacity `cap` >= 2).
            // Returns true if a line (possibly empty, *outLen == 0) was read; false on EOF/error.
            // If a physical line exceeds cap - 1, remaining bytes up to '\n' are cleanly drained
            // and *truncated is set to true.
            // Default implementation reads via get() so legacy custom istream subclasses continue to work.
            virtual bool readLine(char* out, size_t cap, size_t* outLen = nullptr, bool* truncated = nullptr);

            virtual bool readuntil(string& st, char delim, size_t maxLen = 0);

            virtual bool timedOut() const { return false; }
            virtual uint32_t bytesRead() const { return 0; }
    };

    // Zero-copy in-memory C-string / buffer stream (available on both Arduino and STL)
    class istream_cstr : public istream {
        public:
            explicit istream_cstr(const char* data);
            istream_cstr(const char* data, size_t length);

            int peek() override;
            int get() override;
            bool readLine(char* out, size_t cap, size_t* outLen = nullptr, bool* truncated = nullptr) override;
            uint32_t bytesRead() const override { return static_cast<uint32_t>(pos); }

        protected:
            const char* data;
            size_t len;
            size_t pos;
    };

    #ifdef ARDUINO

        // Buffered, timeout-aware, FreeRTOS-friendly Arduino Stream / Client adapter.
        // Reads 512-byte chunks (or caller-supplied buffer, e.g. in PSRAM) and yields
        // periodically so lwIP tcpip_thread is never starved on ESP32.
        class istream_Stream : public istream {
            public:
                static constexpr size_t kDefaultBufSize = 512;

                istream_Stream(Stream& istm,
                               uint32_t timeoutMs = 12000u,
                               uint8_t* externalBuf = nullptr,
                               size_t externalBufSize = 0);

                istream_Stream(Client& client,
                               uint32_t timeoutMs = 12000u,
                               uint8_t* externalBuf = nullptr,
                               size_t externalBufSize = 0);

                int peek() override;
                int get() override;
                bool readLine(char* out, size_t cap, size_t* outLen = nullptr, bool* truncated = nullptr) override;

                bool timedOut() const override { return timedOut_; }
                uint32_t bytesRead() const override { return bytesRead_; }

            protected:
                bool refill();

                Stream& stm;
                Client* client;
                uint8_t inlineBuf[kDefaultBufSize];
                uint8_t* buf;
                size_t bufCap;
                size_t pos;
                size_t len;
                uint32_t timeoutMs;
                uint32_t bytesRead_;
                uint32_t lastYieldMs;
                bool timedOut_;
                bool eof_;
        };

        class istream_String : public istream {
            public:
                istream_String(const String& st);

                int peek() override;
                int get() override;
                bool readLine(char* out, size_t cap, size_t* outLen = nullptr, bool* truncated = nullptr) override;
                uint32_t bytesRead() const override { return static_cast<uint32_t>(pos); }

            protected:
                const String& st;
                size_t pos;
        };

    #else

        class istream_stl : public istream {
            public:
                istream_stl(std::istream& istm);

                int peek() override;
                int get() override;
                bool readLine(char* out, size_t cap, size_t* outLen = nullptr, bool* truncated = nullptr) override;
                uint32_t bytesRead() const override { return bytesRead_; }

            protected:
                std::istream& istm;
                uint32_t bytesRead_;
        };

    #endif
}
#endif

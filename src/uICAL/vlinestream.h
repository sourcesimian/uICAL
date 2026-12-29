/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_vlinestream_h
#define uical_vlinestream_h

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>
#include "uICAL/types.h"

namespace uICAL {
    // Streaming RFC 5545 line reader with 1-line lookahead (no stream::peek()),
    // filter-before-unfold support, and bounded scratch memory.
    class VLineStream {
        public:
            // Predicate called on the property name BEFORE unfolding continuation lines.
            // BEGIN and END lines are always kept regardless of this predicate.
            using filter_t = std::function<bool(const char* propName, size_t propNameLen)>;

            explicit VLineStream(istream& ical, size_t maxLineLength = 512);
            VLineStream(istream& ical, size_t maxLineLength, filter_t filter);

            void setFilter(filter_t filter);

            const VLine_ptr next();
            bool next(VLine_ptr& outLine, Status& status);
            void repeatLine();

            bool sawEndCalendar() const { return sawEndCalendar_; }
            uint32_t linesRead() const { return linesRead_; }

        protected:
            static bool iequalsRaw(const char* a, size_t aLen, const char* b);
            static bool isEndCalendarLine(const char* line, size_t len);
            static size_t extractPropNameLen(const char* line, size_t len);

            istream& ical;
            size_t maxLineLen;
            filter_t filter;

            std::vector<char> lineBuf;
            std::vector<char> nextBuf;
            size_t nextLen;
            bool haveBuffered;
            bool sawEndCalendar_;
            uint32_t linesRead_;

            VLine_ptr currentLine;
            bool repeat;
    };
}
#endif

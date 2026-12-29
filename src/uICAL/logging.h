/*############################################################################
# Copyright (c) 2020 Source Simian  :  https://github.com/sourcesimian/uICAL #
############################################################################*/
#ifndef uical_logging_h
#define uical_logging_h

#if defined(UICAL_LOG_LEVEL)
    #if UICAL_LOG_LEVEL > 0
        #include <cstdio>
        #include <cstring>
        #include <tuple>
    #endif
#endif

#if defined(UICAL_LOG_HANDLER)
    void UICAL_LOG_HANDLER(const char*);
#endif

namespace uICAL {
    #define UICAL_LOGGING_MAX_LEN 256
    #define UICAL_LOG_LEVEL_METRIC   -1
    #define UICAL_LOG_LEVEL_ERROR    1
    #define UICAL_LOG_LEVEL_WARNING  2
    #define UICAL_LOG_LEVEL_INFO     3
    #define UICAL_LOG_LEVEL_DEBUG    4
    #define UICAL_LOG_LEVEL_TRACE    5

    #if (!defined(UICAL_LOG_LEVEL) || (UICAL_LOG_LEVEL == 0))
        #define log_error(...)   (void)0
        #define log_warning(...) (void)0
        #define log_info(...)    (void)0
        #define log_debug(...)   (void)0
        #define log_trace(...)   (void)0
    #else
        enum class _logging_level {
            metric  = UICAL_LOG_LEVEL_METRIC,
            error   = UICAL_LOG_LEVEL_ERROR,
            warning = UICAL_LOG_LEVEL_WARNING,
            info    = UICAL_LOG_LEVEL_INFO,
            debug   = UICAL_LOG_LEVEL_DEBUG,
            trace   = UICAL_LOG_LEVEL_TRACE,
        };

        void _logging_null(const char *fmt, ...);
        const char* _logging_level_str(_logging_level level);

        #if !defined(UICAL_LOG_HANDLER)
            void _logging_handler(const char* log);
        #endif

        inline const char* _logging_basename(const char* path) {
            const char* slash = std::strrchr(path, '/');
            const char* bslash = std::strrchr(path, '\\');
            const char* sep = (slash && bslash) ? (slash > bslash ? slash : bslash)
                                                : (slash ? slash : bslash);
            return sep ? sep + 1 : path;
        }

        template<typename... Args>
        void _logging_msg(_logging_level level,
                          const char* file, int lineNo, const char* func,
                          const char* fmt, Args... args) {
            constexpr std::size_t max = UICAL_LOGGING_MAX_LEN;
            char buf[max];
            int n = std::snprintf(buf, max, "[uICAL:%s] [%s:%d] %s(): ",
                                  _logging_level_str(level), file, lineNo, func);
            std::size_t pos = (n > 0) ? static_cast<std::size_t>(n) : 0;
            bool truncated = false;
            if (pos >= max - 1) {
                pos = max - 1;
                truncated = true;
            } else {
                int m = std::snprintf(buf + pos, max - pos, fmt, args...);
                if (m > 0) {
                    if (static_cast<std::size_t>(m) >= max - pos) {
                        truncated = true;
                    }
                }
            }
            if (truncated && max >= 3) {
                buf[max - 3] = ' ';
                buf[max - 2] = '~';
                buf[max - 1] = '\0';
            }
            #if defined(UICAL_LOG_HANDLER)
                UICAL_LOG_HANDLER(buf);
            #else
                _logging_handler(buf);
            #endif
        }

        #define UICAL_FILENAME (uICAL::_logging_basename(__FILE__))

        #if (UICAL_LOG_LEVEL >= UICAL_LOG_LEVEL_ERROR)
            #define log_error(...)      uICAL::_logging_msg(uICAL::_logging_level::error, UICAL_FILENAME, __LINE__, __func__, __VA_ARGS__)
        #else
            #define log_error(...)      (void)0
        #endif

        #if (UICAL_LOG_LEVEL >= UICAL_LOG_LEVEL_WARNING)
            #define log_warning(...)    uICAL::_logging_msg(uICAL::_logging_level::warning, UICAL_FILENAME, __LINE__, __func__, __VA_ARGS__)
        #else
            #define log_warning(...)    (void)0
        #endif

        #if (UICAL_LOG_LEVEL >= UICAL_LOG_LEVEL_INFO)
            #define log_info(...)       uICAL::_logging_msg(uICAL::_logging_level::info, UICAL_FILENAME, __LINE__, __func__, __VA_ARGS__)
        #else
            #define log_info(...)       (void)0
        #endif

        #if (UICAL_LOG_LEVEL >= UICAL_LOG_LEVEL_DEBUG)
            #define log_debug(...)      uICAL::_logging_msg(uICAL::_logging_level::debug, UICAL_FILENAME, __LINE__, __func__, __VA_ARGS__)
        #else
            #define log_debug(...)      (void)0
        #endif

        #if (UICAL_LOG_LEVEL >= UICAL_LOG_LEVEL_TRACE)
            #define log_trace(...)      uICAL::_logging_msg(uICAL::_logging_level::trace, UICAL_FILENAME, __LINE__, __func__, __VA_ARGS__)
        #else
            #define log_trace(...)      (void)0
        #endif

    #endif
}
#endif

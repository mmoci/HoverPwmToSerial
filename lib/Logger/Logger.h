#pragma once

#include <Arduino.h>
#include <cstdio>

#ifndef LOG_LEVEL
#define LOG_LEVEL 3   // 0 none, 1 error, 2 warn, 3 info, 4 debug, 5 verbose
#endif

#if LOG_LEVEL >= 1
#define LOG_ERROR(tag, message, args...) do { Logger::log("ERROR", tag, message, ##args); } while(0)
#else
#define LOG_ERROR(tag, message, args...) do { } while(0)
#endif

#if LOG_LEVEL >= 2
#define LOG_WARN(tag, message, args...) do { Logger::log("WARN", tag, message, ##args); } while(0)
#else
#define LOG_WARN(tag, message, args...) do { } while(0)
#endif

#if LOG_LEVEL >= 3
#define LOG_INFO(tag, message, args...) do { Logger::log("INFO", tag, message, ##args); } while(0)
#else
#define LOG_INFO(tag, message, args...) do { } while(0)
#endif

#if LOG_LEVEL >= 4
#define LOG_DEBUG(tag, message, args...) do { Logger::log("DEBUG", tag, message, ##args); } while(0)
#else
#define LOG_DEBUG(tag, message, args...) do { } while(0)
#endif

#if LOG_LEVEL >= 5
#define LOG_VERBOSE(tag, message, args...) do { Logger::log("VERBOSE", tag, message, ##args); } while(0)
#else
#define LOG_VERBOSE(tag, message, args...) do { } while(0)
#endif

namespace Logger
{
    // Format raw milliseconds as HH:MM:SS.mmm for readability
    inline char* log_fmt_time(char* buf, std::size_t buf_size, unsigned long ms)
    {
        unsigned long s = ms / 1000;
        unsigned long m = s / 60;
        unsigned long h = m / 60;
        snprintf(buf, buf_size, "%02lu:%02lu:%02lu.%03lu", h, m % 60, s % 60, ms % 1000);
        return buf;
    }

    template<typename... Args>
    inline void log(const char* level, const char* tag, const char* message, Args... args)
    {
        char log_time[16];
        char log_message[256]{};
        snprintf(log_message, sizeof(log_message), message, args...);
        const char* formattedTime = Logger::log_fmt_time(log_time, sizeof(log_time), millis());

        Serial.printf("[%s] [%s] %s: %s\n", level, formattedTime, tag, log_message);
    }
}
#ifndef LOG_H
#define LOG_H

#include <android/log.h>

#define LOG_VERB(fmt, ...)  __android_log_print(ANDROID_LOG_VERBOSE, "LIBSHADERTOY", (fmt), ##__VA_ARGS__)
#define LOG_INFO(fmt, ...)  __android_log_print(ANDROID_LOG_INFO,    "LIBSHADERTOY", (fmt), ##__VA_ARGS__)
#define LOG_WARN(fmt, ...)  __android_log_print(ANDROID_LOG_WARN,    "LIBSHADERTOY", (fmt), ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) __android_log_print(ANDROID_LOG_ERROR,   "LIBSHADERTOY", (fmt), ##__VA_ARGS__)

#endif // LOG_H

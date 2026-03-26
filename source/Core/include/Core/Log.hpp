#pragma once
#include <quill/LogMacros.h>
#include <quill/Logger.h>
#include <quill/sinks/Sink.h>

namespace Log {
void initialize(Span<Rc<quill::Sink>> additionalSinks = {});
quill::Logger *instance();
}; // namespace Log

#define DNH_LOG_TRACE_L3(fmt, ...) LOG_TRACE_L3(Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_TRACE_L2(fmt, ...) LOG_TRACE_L2(Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_TRACE_L1(fmt, ...) LOG_TRACE_L1(Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_DEBUG(fmt, ...) LOG_DEBUG(Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_INFO(fmt, ...) LOG_INFO(Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_NOTICE(fmt, ...) LOG_NOTICE(Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_WARNING(fmt, ...) LOG_WARNING(Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_ERROR(fmt, ...) LOG_ERROR(Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_CRITICAL(fmt, ...) LOG_CRITICAL(Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_BACKTRACE(fmt, ...) LOG_BACKTRACE(Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_DYNAMIC(log_level, fmt, ...) LOG_DYNAMIC(Log::instance(), log_level, fmt, ##__VA_ARGS__)
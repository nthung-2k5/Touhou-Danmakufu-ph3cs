#pragma once
#include <quill/LogMacros.h>
#include <quill/Logger.h>
#include <quill/sinks/Sink.h>

namespace danmakufu {
namespace Log {
void initialize(Span<Rc<quill::Sink>> additionalSinks = {});
quill::Logger *instance();
} // namespace Log

#define DNH_LOG_TRACE_L3(fmt, ...) LOG_TRACE_L3(danmakufu::Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_TRACE_L2(fmt, ...) LOG_TRACE_L2(danmakufu::Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_TRACE_L1(fmt, ...) LOG_TRACE_L1(danmakufu::Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_DEBUG(fmt, ...) LOG_DEBUG(danmakufu::Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_INFO(fmt, ...) LOG_INFO(danmakufu::Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_NOTICE(fmt, ...) LOG_NOTICE(danmakufu::Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_WARNING(fmt, ...) LOG_WARNING(danmakufu::Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_ERROR(fmt, ...) LOG_ERROR(danmakufu::Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_CRITICAL(fmt, ...) LOG_CRITICAL(danmakufu::Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_BACKTRACE(fmt, ...) LOG_BACKTRACE(danmakufu::Log::instance(), fmt, ##__VA_ARGS__)
#define DNH_LOG_DYNAMIC(log_level, fmt, ...) LOG_DYNAMIC(danmakufu::Log::instance(), log_level, fmt, ##__VA_ARGS__)
} // namespace danmakufu

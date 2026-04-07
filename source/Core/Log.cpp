#include "Log.hpp"

#include <quill/Backend.h>
#include <quill/Frontend.h>
#include <quill/sinks/ConsoleSink.h>

quill::Logger *Log::instance() {
  static quill::Logger *logger = quill::Frontend::get_logger("Danmakufu");
  return logger;
}

void Log::initialize(const Span<Rc<quill::Sink>> additionalSinks) {
  quill::Backend::start();
  Vec<Rc<quill::Sink>> sinks;

  sinks.push_back(quill::Frontend::create_or_get_sink<quill::ConsoleSink>("Console"));
  for (const auto &sink : additionalSinks) {
    if (sink) sinks.push_back(sink);
  }

  auto *logger = quill::Frontend::create_or_get_logger("Danmakufu", sinks);
  logger->set_log_level(quill::LogLevel::TraceL3);
}
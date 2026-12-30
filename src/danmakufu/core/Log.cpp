#include "danmakufu/core/Log.hpp"

#include <quill/Backend.h>
#include <quill/Frontend.h>
#include <quill/sinks/ConsoleSink.h>

using namespace danmakufu;

quill::Logger *Log::instance() {
  static quill::Logger *logger = nullptr;
  if (logger) return logger;

  logger = quill::Frontend::get_logger("Danmakufu");
  if (logger) return logger;

  // Called before initialize() (e.g. while the configuration files are read, which decides the sinks):
  // log to the console through a bootstrap logger instead of dereferencing null. Not cached, so the
  // real logger takes over as soon as initialize() has created it.
  quill::Backend::start();
  return quill::Frontend::create_or_get_logger(
    "Danmakufu.Boot", quill::Frontend::create_or_get_sink<quill::ConsoleSink>("Console")
  );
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
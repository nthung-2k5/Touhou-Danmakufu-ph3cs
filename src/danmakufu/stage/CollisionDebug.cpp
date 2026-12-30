#include "danmakufu/stage/CollisionDebug.hpp"

#include "danmakufu/core/Log.hpp"

#include <algorithm>
#include <fstream>

using namespace danmakufu;
using namespace danmakufu::stage;

namespace danmakufu::stage::CollisionDebug {
Options &options() {
  static Options instance;
  return instance;
}

void parseOptions(const Vec<String> &args) {
  for (size_t i = 0; i < args.size(); ++i) {
    if (args[i] == "--show-hitboxes") {
      options().showHitboxes = true;
    } else if (args[i] == "--collision-stats" && i + 1 < args.size()) {
      // absolute now: the working directory is not promised to stay
      options().statsPath = fs::absolute(args[++i]).generic_string();
    }
  }
}

void Recorder::write(const String &path, const size_t warmUp) const {
  if (frames_.empty()) return; // a stage that never ran (one is made ahead of time): it must not overwrite a real summary

  if (frames_.size() <= warmUp) {
    DNH_LOG_WARNING("Collision stats: only {} frames ran, nothing to write after {} of warm-up", frames_.size(), warmUp);
    return;
  }

  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out) {
    DNH_LOG_ERROR("Collision stats: cannot write [{}]", path);
    return;
  }

  constexpr std::pair<const char *, float Frame::*> COLUMNS[] = {
    {"registerUs", &Frame::registerUs}, {"pairUs", &Frame::pairUs},   {"hitUs", &Frame::hitUs},
    {"clearUs", &Frame::clearUs},       {"stageUs", &Frame::stageUs}, {"frameUs", &Frame::frameUs},
    {"shots", &Frame::shots},           {"targets", &Frame::targets}, {"candidates", &Frame::candidates},
    {"hits", &Frame::hits},
  };

  const size_t count = frames_.size() - warmUp;
  out << "{\n  \"frames\": " << count << ",\n  \"warmUpFrames\": " << warmUp;
  Vec<float> values(count);
  for (const auto &[name, column] : COLUMNS) {
    double sum = 0;
    for (size_t i = 0; i < count; ++i) {
      values[i] = frames_[warmUp + i].*column;
      sum += values[i];
    }
    std::ranges::sort(values);
    out << std::format(",\n  \"{}\": {{\"mean\": {:.1f}, \"median\": {:.1f}, \"p95\": {:.1f}, \"max\": {:.1f}}}", name,
                       sum / static_cast<double>(count), values[count / 2], values[(count - 1) * 95 / 100], values.back());
  }
  out << "\n}\n";
}
} // namespace danmakufu::stage::CollisionDebug

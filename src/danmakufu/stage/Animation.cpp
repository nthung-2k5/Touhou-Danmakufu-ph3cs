#include "danmakufu/stage/Animation.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/stage/Movement.hpp"
#include "danmakufu/stage/StageController.hpp"

#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/script/PrimitiveObjects.hpp"
#include "danmakufu/input/Input.hpp"

#include <charconv>
#include <cmath>
#include <numbers>
#include <sstream>

namespace danmakufu::stage {

bool AnimationAsset::Condition::holds(const double actual) const {
  switch (op) {
  case Eq: return actual == value;
  case Ne: return actual != value;
  case Lt: return actual < value;
  case Gt: return actual > value;
  case Le: return actual <= value;
  case Ge: return actual >= value;
  }
  return false;
}

int AnimationAsset::findClip(const String &name) const {
  for (size_t i = 0; i < clips.size(); ++i) {
    if (clips[i].name == name) return static_cast<int>(i);
  }
  return -1;
}

namespace {

Vec<String> words(const String &line) {
  Vec<String> out;
  std::istringstream in(line);
  String word;
  while (in >> word) out.push_back(word);
  return out;
}

bool number(const String &text, double &out) {
  const char *end = text.data() + text.size();
  const auto [ptr, ec] = std::from_chars(text.data(), end, out);
  return ec == std::errc{} && ptr == end;
}

bool integer(const String &text, int &out) {
  const char *end = text.data() + text.size();
  const auto [ptr, ec] = std::from_chars(text.data(), end, out);
  return ec == std::errc{} && ptr == end;
}

bool op(const String &text, AnimationAsset::Condition::Op &out) {
  using Op = AnimationAsset::Condition::Op;
  static const std::pair<const char *, Op> OPS[] = {{"==", Op::Eq}, {"!=", Op::Ne}, {"<", Op::Lt},
                                                    {">", Op::Gt},  {"<=", Op::Le}, {">=", Op::Ge}};
  for (const auto &[name, value] : OPS) {
    if (text == name) {
      out = value;
      return true;
    }
  }
  return false;
}

} // namespace

bool AnimationAsset::parse(const String &text, AnimationAsset &out, String *error) {
  out = {};
  // Rules name clips that may come later in the file: resolved at the end
  struct PendingRule {
    Rule rule;
    String clip;
    int line;
  };
  Vec<PendingRule> pending;

  std::istringstream lines(text);
  String line;
  int lineNumber = 0;
  auto fail = [&](const String &why) {
    if (error) *error = "line " + std::to_string(lineNumber) + ": " + why;
    return false;
  };

  while (std::getline(lines, line)) {
    ++lineNumber;
    if (const size_t hash = line.find('#'); hash != String::npos) line.resize(hash);
    const Vec<String> w = words(line);
    if (w.empty()) continue;

    if (w[0] == "texture") {
      if (w.size() != 2) return fail("texture takes one file name");
      out.texture = w[1];
    } else if (w[0] == "frame") {
      Frame frame;
      if (w.size() != 6) return fail("frame takes a name and four numbers: left top right bottom");
      frame.name = w[1];
      if (!integer(w[2], frame.left) || !integer(w[3], frame.top) || !integer(w[4], frame.right) || !integer(w[5], frame.bottom)) {
        return fail("frame " + frame.name + ": left top right bottom must be whole numbers");
      }
      out.frames.push_back(frame);
    } else if (w[0] == "clip") {
      Clip clip;
      if (w.size() < 3) return fail("clip takes a name and at least one frame");
      clip.name = w[1];
      for (size_t i = 2; i < w.size(); ++i) {
        if (w[i] == "rate") {
          if (i + 1 >= w.size() || !integer(w[i + 1], clip.rate) || clip.rate < 1) return fail("rate takes a whole number, at least 1");
          ++i;
        } else if (w[i] == "once") {
          clip.loop = false;
        } else {
          int index = -1;
          for (size_t f = 0; f < out.frames.size(); ++f) {
            if (out.frames[f].name == w[i]) index = static_cast<int>(f);
          }
          if (index < 0) return fail("clip " + clip.name + ": no frame named " + w[i] + " (frames come before the clips using them)");
          clip.frames.push_back(index);
        }
      }
      if (clip.frames.empty()) return fail("clip " + clip.name + " has no frames");
      out.clips.push_back(clip);
    } else if (w[0] == "when") {
      // when <condition> [and <condition>]... -> <clip>
      size_t arrow = 0;
      for (size_t i = 1; i < w.size(); ++i) {
        if (w[i] == "->") arrow = i;
      }
      if (arrow == 0 || arrow + 2 != w.size()) return fail("a rule is: when <condition> [and <condition>]... -> <clip>");

      PendingRule rule{.clip = w[arrow + 1], .line = lineNumber};
      size_t i = 1;
      while (i < arrow) {
        Condition condition;
        if (w[i] == "not") {
          if (i + 1 >= arrow) return fail("not takes a value name");
          condition = {.name = w[i + 1], .op = Condition::Eq, .value = 0};
          i += 2;
        } else if (i + 2 < arrow && op(w[i + 1], condition.op)) {
          condition.name = w[i];
          if (!number(w[i + 2], condition.value)) return fail("not a number: " + w[i + 2]);
          i += 3;
        } else {
          condition = {.name = w[i], .op = Condition::Ne, .value = 0};
          i += 1;
        }
        rule.rule.conditions.push_back(condition);
        if (i < arrow) {
          if (w[i] != "and") return fail("conditions are joined with `and`, not " + w[i]);
          ++i;
          if (i >= arrow) return fail("`and` needs a condition after it");
        }
      }
      if (rule.rule.conditions.empty()) return fail("a rule needs a condition");
      pending.push_back(rule);
    } else {
      return fail("unknown entry " + w[0] + " (texture, frame, clip, when)");
    }
  }

  if (out.clips.empty()) {
    lineNumber = 0;
    return fail("there must be at least one clip");
  }
  for (PendingRule &rule : pending) {
    rule.rule.clip = out.findClip(rule.clip);
    if (rule.rule.clip < 0) {
      lineNumber = rule.line;
      return fail("no clip named " + rule.clip);
    }
    out.rules.push_back(rule.rule);
  }
  return true;
}

// ---- AnimatorList ----

namespace {

script::SpriteObject2D *spriteOf(StageController &stage, const int32_t handle) {
  auto *object = dynamic_cast<script::SpriteObject2D *>(stage.GetMainObjectManager()->GetObjectPointer(handle));
  return object && !object->IsDeleted() ? object : nullptr;
}

String directoryOf(const String &path) {
  const size_t slash = path.find_last_of("/\\");
  return slash == String::npos ? String{} : path.substr(0, slash + 1);
}

// The keys the rules can read as key.<name>: 1 while pushed or held (they follow a replay's keys when one plays).
bool keyValue(const String &name, double &out) {
  static const std::pair<const char *, VirtualKey> KEYS[] = {
    {"key.left", VirtualKey::KEY_LEFT}, {"key.right", VirtualKey::KEY_RIGHT}, {"key.up", VirtualKey::KEY_UP},
    {"key.down", VirtualKey::KEY_DOWN}, {"key.shot", VirtualKey::KEY_SHOT},   {"key.bomb", VirtualKey::KEY_BOMB},
    {"key.focus", VirtualKey::KEY_SLOWMOVE},
  };
  for (const auto &[key, virtualKey] : KEYS) {
    if (name == key) {
      const KeyState state = Input::instance().getVirtualKeyState(virtualKey);
      out = state == KeyState::KEY_PUSH || state == KeyState::KEY_HOLD ? 1 : 0;
      return true;
    }
  }
  return false;
}

} // namespace

AnimatorList::Animator *AnimatorList::find(const int32_t handle) {
  for (Animator &animator : mAnimators) {
    if (animator.handle == handle) return &animator;
  }
  return nullptr;
}

bool AnimatorList::attach(StageController &stage, const int32_t handle, const String &path) {
  script::SpriteObject2D *sprite = spriteOf(stage, handle);
  if (!sprite) return false;

  Rc<const AnimationAsset> asset;
  if (const auto known = mAssets.find(path); known != mAssets.end()) {
    asset = known->second;
  } else {
    Rc<Stream> stream = engine().files().getFileStream(path);
    if (!stream) {
      DNH_LOG_ERROR("animation: cannot read {}", path);
      return false;
    }
    Vec<byte> buffer(stream->length());
    stream->read(buffer);
    auto parsed = std::make_shared<AnimationAsset>();
    String error;
    if (!AnimationAsset::parse(String(reinterpret_cast<const char *>(buffer.data()), buffer.size()), *parsed, &error)) {
      DNH_LOG_ERROR("animation {}: {}", path, error);
      return false;
    }
    if (!parsed->texture.empty()) parsed->texture = directoryOf(path) + parsed->texture;
    asset = parsed;
    mAssets.emplace(path, asset);
  }

  if (!asset->texture.empty()) {
    const Rc<Texture> texture = TextureManager::instance().createFromFile(asset->texture, true);
    if (texture && texture->state() != AssetState::Error) sprite->SetTexture(texture);
  }

  Animator *animator = find(handle);
  if (!animator) animator = &mAnimators.emplace_back();
  *animator = Animator{.handle = handle, .asset = asset};
  return true;
}

void AnimatorList::detach(const int32_t handle) {
  std::erase_if(mAnimators, [handle](const Animator &animator) { return animator.handle == handle; });
}

void AnimatorList::set(const int32_t handle, const String &name, const double value) {
  Animator *animator = find(handle);
  if (!animator) return;
  for (auto &[key, current] : animator->values) {
    if (key == name) {
      current = value;
      return;
    }
  }
  animator->values.emplace_back(name, value);
}

String AnimatorList::clip(const int32_t handle) const {
  for (const Animator &animator : mAnimators) {
    if (animator.handle == handle && animator.clip >= 0) return animator.asset->clips[animator.clip].name;
  }
  return {};
}

void AnimatorList::work(StageController &stage) {
  std::erase_if(mAnimators, [&](const Animator &animator) { return spriteOf(stage, animator.handle) == nullptr; });

  for (Animator &animator : mAnimators) {
    script::SpriteObject2D *sprite = spriteOf(stage, animator.handle);
    const AnimationAsset &asset = *animator.asset;

    double speed = 0, radians = 0; // the engine keeps angles in radians; the rules see degrees, as scripts do
    if (auto *move = dynamic_cast<MoveObject *>(sprite)) {
      speed = move->GetSpeed();
      radians = move->GetDirectionAngle();
    }
    const double angle = radians * 180.0 / std::numbers::pi;
    auto value = [&](const String &name) -> double {
      if (name == "speed") return speed;
      if (name == "angle") return angle;
      if (name == "vx") return speed * std::cos(radians);
      if (name == "vy") return speed * std::sin(radians);
      if (double key = 0; name.starts_with("key.") && keyValue(name, key)) return key;
      for (const auto &[key, v] : animator.values) {
        if (key == name) return v;
      }
      return 0;
    };

    int next = animator.clip < 0 ? 0 : animator.clip;
    for (const AnimationAsset::Rule &rule : asset.rules) {
      bool holds = true;
      for (const AnimationAsset::Condition &condition : rule.conditions) {
        if (!condition.holds(value(condition.name))) {
          holds = false;
          break;
        }
      }
      if (holds) {
        next = rule.clip;
        break;
      }
    }

    if (next != animator.clip) {
      animator.clip = next;
      animator.time = 0;
    } else {
      ++animator.time;
    }

    const AnimationAsset::Clip &clip = asset.clips[animator.clip];
    const int count = static_cast<int>(clip.frames.size());
    int step = animator.time / clip.rate;
    step = clip.loop ? step % count : std::min(step, count - 1);
    const int frame = clip.frames[step];
    if (frame == animator.shown) continue;

    animator.shown = frame;
    if (Sprite2D *drawn = sprite->GetSpritePointer()) {
      const AnimationAsset::Frame &f = asset.frames[frame];
      drawn->sourceRect(rect(irect{f.left, f.top, f.right - f.left, f.bottom - f.top}));
      drawn->destinationCenter();
    }
  }
}

} // namespace danmakufu::stage

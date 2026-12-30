#pragma once

#include <type_traits>

namespace danmakufu {
// One instance of T for the whole process, made on first use. T must be final, so no subclass can make a second one.
template <class T> class Singleton {
protected:
  Singleton() = default;
  virtual ~Singleton() = default;

public:
  static T &instance()
    requires std::is_final_v<T>
  {
    static_assert(
      std::is_final_v<T>, "Singleton<T> can only be instantiated with final classes to preserve the singleton property."
    );
    static T instance;
    return instance;
  }

  Singleton(const Singleton &) = delete;
  Singleton &operator=(const Singleton &) = delete;
  Singleton(Singleton &&) = delete;
  Singleton &operator=(Singleton &&) = delete;
};
} // namespace danmakufu

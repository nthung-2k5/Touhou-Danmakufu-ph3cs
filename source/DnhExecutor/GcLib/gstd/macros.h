#ifndef MACROS_H
#define MACROS_H

#define DECL_ATTR_DETAILED(name, type, keyword1, keyword2)                                                             \
  keyword1 type get##name() keyword2;                                                                                  \
  keyword1 void set##name(type value);

#define DECL_ATTR(name, type) DECL_ATTR_DETAILED(name, type, , const)
#define DECL_ATTR_VIRT(name, type) DECL_ATTR_DETAILED(name, type, virtual, const)
#define DECL_ATTR_STATIC(name, type) DECL_ATTR_DETAILED(name, type, static, )
#define DECL_ATTR_INLINE(name, type, loc)                                                                              \
  type get##name() const { return loc; }                                                                               \
  void set##name(type value) { loc = value; }

#define DEF_ATTR_RD_SIMPLE_DETAILED(klass, name, type, location, keyword1)                                             \
  type klass ::get##name() keyword1 {                                                                                  \
    guardDisposed();                                                                                                   \
    return location;                                                                                                   \
  }

#define DEF_ATTR_SIMPLE_DETAILED(klass, name, type, location, keyword1)                                                \
  DEF_ATTR_RD_SIMPLE_DETAILED(klass, name, type, location, keyword1)                                                   \
  void klass ::set##name(type value) {                                                                                 \
    guardDisposed();                                                                                                   \
    location = value;                                                                                                  \
  }

#define DEF_ATTR_RD_SIMPLE(klass, name, type, location) DEF_ATTR_RD_SIMPLE_DETAILED(klass, name, type, location, const)
#define DEF_ATTR_SIMPLE(klass, name, type, location) DEF_ATTR_SIMPLE_DETAILED(klass, name, type, location, const)

#define DEF_ATTR_SIMPLE_STATIC(klass, name, type, location) DEF_ATTR_SIMPLE_DETAILED(klass, name, type, location, )

#define ABOUT_TO_ACCESS_NOOP                                                                                           \
  void aboutToAccess() const {}

#define ABOUT_TO_ACCESS_DISP                                                                                           \
  void aboutToAccess() const { guardDisposed(); }

#define appState AppState::getInstance()
#define config Config::instance()

#define DECL_PIMPL                                                                                                     \
  struct Impl;                                                                                                         \
  std::unique_ptr<Impl> impl;

#define MAKE_ARRAY(name, type) auto name = std::to_array<type>
#define MEYERS_SINGLETON(classname)                                                                                    \
public:                                                                                                                \
  static classname &instance() {                                                                                       \
    static classname instance;                                                                                         \
    return instance;                                                                                                   \
  }                                                                                                                    \
                                                                                                                       \
  classname(const classname &) = delete;                                                                               \
  classname(classname &&) = delete;                                                                                    \
                                                                                                                       \
  classname &operator=(const classname &) = delete;                                                                    \
  classname &operator=(classname &&) = delete;                                                                         \
                                                                                                                       \
private:                                                                                                               \
  classname()

#endif // MACROS_H

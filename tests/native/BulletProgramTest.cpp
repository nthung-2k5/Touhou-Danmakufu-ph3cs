#include <doctest/doctest.h>

#include "danmakufu/bullet/BulletMath.hpp"
#include "danmakufu/bullet/Compiler.hpp"
#include "danmakufu/bullet/Library.hpp"
#include "danmakufu/bullet/Movement.hpp"
#include "danmakufu/bullet/Random.hpp"
#include "danmakufu/bullet/Vm.hpp"

#include <bit>
#include <cmath>
#include <map>
#include <string>
#include <vector>

using namespace danmakufu::bullet;

namespace {
CompiledProgram compile(const std::string &source) {
  std::vector<Diagnostic> errors;
  std::optional<CompiledProgram> program = compileProgram(source, "test.bullet", errors);
  for (const Diagnostic &error : errors) MESSAGE(error.format());
  REQUIRE(program.has_value());
  return std::move(*program);
}

// The messages of a program that must not compile
std::vector<std::string> errorsOf(const std::string &source) {
  std::vector<Diagnostic> errors;
  CHECK_FALSE(compileProgram(source, "test.bullet", errors).has_value());
  std::vector<std::string> messages;
  for (const Diagnostic &error : errors) messages.push_back(error.format());
  return messages;
}

bool mentions(const std::vector<std::string> &messages, const std::string &text) {
  for (const std::string &message : messages)
    if (message.find(text) != std::string::npos) return true;
  for (const std::string &message : messages) MESSAGE(message);
  return false;
}

// A minimal host: one column per built-in, one batch and one group row
struct Bullets {
  const CompiledProgram &program;
  size_t count;
  std::array<std::vector<uint32_t>, columnCount> columns;
  std::vector<std::vector<uint32_t>> state;
  std::vector<uint32_t *> statePointers;
  std::vector<uint32_t> batch;
  std::vector<uint32_t> group;
  std::vector<int32_t> styles;
  std::vector<float> enemies;
  std::vector<uint16_t> emitted;
  std::vector<EmitRequest> emits;
  RunDiagnostics diagnostics;
  std::array<uint32_t, globalCount> globals{};
  Vm vm;

  Bullets(const CompiledProgram &p, const size_t n) : program(p), count(n) {
    for (auto &column : columns) column.assign(n, 0);
    state.assign(static_cast<size_t>(p.stateSlots), std::vector<uint32_t>(n, 0));
    for (auto &slot : state) statePointers.push_back(slot.data());
    batch.assign(static_cast<size_t>(std::max(p.batchSlots, 1)), 0);
    group.assign(static_cast<size_t>(std::max(p.groupSlots, 1)), 0);
    for (size_t i = 0; i < p.styleNames.size(); ++i) styles.push_back(100 + static_cast<int32_t>(i));
    p.fillDefaults(batch.data(), false, styles, 7);
    p.fillDefaults(group.data(), true, styles, 7);
    emitted.assign(n, 0);
    for (size_t i = 0; i < n; ++i) {
      setI(Column::Index, i, static_cast<int32_t>(i));
      setI(Column::Count, i, static_cast<int32_t>(n));
      setI(Column::Seed, i, static_cast<int32_t>(1000 + i));
      setI(Column::Style, i, 7);
      set(Column::Scale, i, 1.0f);
      set(Column::Alpha, i, 1.0f);
    }
  }

  void set(const Column c, const size_t i, const float value) { columns[static_cast<size_t>(c)][i] = std::bit_cast<uint32_t>(value); }

  void setI(const Column c, const size_t i, const int32_t value) {
    columns[static_cast<size_t>(c)][i] = static_cast<uint32_t>(value);
  }

  float get(const Column c, const size_t i) const { return std::bit_cast<float>(columns[static_cast<size_t>(c)][i]); }

  int32_t getI(const Column c, const size_t i) const { return static_cast<int32_t>(columns[static_cast<size_t>(c)][i]); }

  float stateF(const size_t slot, const size_t i) const { return std::bit_cast<float>(state[slot][i]); }

  void global(const Global g, const float value) { globals[static_cast<size_t>(g)] = std::bit_cast<uint32_t>(value); }

  void globalI(const Global g, const int32_t value) { globals[static_cast<size_t>(g)] = static_cast<uint32_t>(value); }

  void run(const Hook hook, const uint32_t *rows = nullptr, const size_t rowCount = 0) {
    ExecContext context;
    context.count = rows ? rowCount : count;
    context.rows = rows;
    for (size_t c = 0; c < columnCount; ++c) context.columns[c] = columns[c].data();
    context.state = statePointers;
    context.batchUniforms = batch.data();
    context.groupUniforms = group.data();
    context.styles = styles;
    context.globals = globals;
    context.enemies = enemies;
    context.emitted = emitted.data();
    context.emits = &emits;
    context.diagnostics = &diagnostics;
    vm.run(program, hook, context);
  }

  // One frame of the host: spawn on AGE 0, update, then AGE + 1
  void frame() {
    std::vector<uint32_t> fresh;
    for (size_t i = 0; i < count; ++i)
      if (getI(Column::Age, i) == 0) fresh.push_back(static_cast<uint32_t>(i));
    std::fill(emitted.begin(), emitted.end(), uint16_t{0});
    if (!fresh.empty()) run(Hook::Spawn, fresh.data(), fresh.size());
    run(Hook::Update);
    for (size_t i = 0; i < count; ++i) setI(Column::Age, i, getI(Column::Age, i) + 1);
  }
};

size_t countOps(const HookCode &code, const Op op) {
  size_t n = 0;
  for (const Instr &in : code.code)
    if (in.op == op) ++n;
  return n;
}
} // namespace

TEST_SUITE("BulletProgram") {
  TEST_CASE("the math library gives fixed bits") {
    // Pinned: these must never change between platforms or engine versions
    CHECK(std::bit_cast<uint32_t>(math::sinDeg(1.0f)) == 0x3c8ef859u);
    CHECK(std::bit_cast<uint32_t>(math::cosDeg(37.5f)) == 0x3f4b1934u);
    CHECK(std::bit_cast<uint32_t>(math::atan2Deg(0.3f, -2.0f)) == 0x432b7820u);
    CHECK(std::bit_cast<uint32_t>(math::pow(1.7f, 3.3f)) == 0x40b85854u);
    CHECK(std::bit_cast<uint32_t>(math::exp(2.5f)) == 0x4142eb7fu);
    CHECK(std::bit_cast<uint32_t>(math::log(10.0f)) == 0x40135d8eu);
    CHECK(std::bit_cast<uint32_t>(math::tanDeg(80.0f)) == 0x40b57b24u);

    CHECK(math::sinDeg(90.0f) == 1.0f);
    CHECK(math::sinDeg(30.0f) == 0.5f);
    CHECK(math::cosDeg(0.0f) == 1.0f);
    CHECK(math::cosDeg(90.0f) == 0.0f);
    CHECK(math::sinDeg(-90.0f) == -1.0f);
    CHECK(math::sinDeg(450.0f) == 1.0f);
    CHECK(math::atan2Deg(1.0f, 1.0f) == 45.0f);
    CHECK(math::atan2Deg(0.0f, -1.0f) == 180.0f);
    CHECK(math::atan2Deg(-1.0f, 0.0f) == -90.0f);
    CHECK(math::asinDeg(1.0f) == 90.0f);
    CHECK(math::acosDeg(-1.0f) == 180.0f);
    CHECK(math::pow(2.0f, 10.0f) == 1024.0f);
    CHECK(math::pow(-2.0f, 3.0f) == -8.0f);
    CHECK(std::isnan(math::pow(-2.0f, 0.5f)));
    CHECK(math::exp(0.0f) == 1.0f);
    CHECK(math::log(1.0f) == 0.0f);
    CHECK(math::mod(-1.0f, 360.0f) == 359.0f);
    CHECK(math::round(-2.5f) == -3.0f);
    CHECK(math::toInt(-3.9f) == -3);
    CHECK(math::toInt(NAN) == 0);
    CHECK(math::toInt(3e9f) == 0);
    CHECK(math::idiv(7, 0) == 0);
    CHECK(math::imod(7, 0) == 0);
    CHECK(math::idiv(INT32_MIN, -1) == INT32_MIN);

    // Close to the C library everywhere
    for (int i = -3600; i <= 3600; i += 7) {
      const float d = static_cast<float>(i) * 0.37f;
      const double r = static_cast<double>(d) * 3.14159265358979323846 / 180.0;
      CHECK(std::fabs(math::sinDeg(d) - std::sin(r)) < 1e-6);
      CHECK(std::fabs(math::cosDeg(d) - std::cos(r)) < 1e-6);
    }
    for (int i = -50; i <= 50; ++i) {
      const float x = static_cast<float>(i) * 0.31f;
      CHECK(std::fabs(math::atanDeg(x) - std::atan(x) * 180.0 / 3.14159265358979323846) < 1e-4);
      CHECK(std::fabs(math::exp(x) - std::exp(static_cast<double>(x))) <= std::exp(static_cast<double>(x)) * 1e-6);
      if (x > 0) CHECK(std::fabs(math::log(x) - std::log(static_cast<double>(x))) < 1e-6);
    }
  }

  TEST_CASE("random values are fixed hashes") {
    CHECK(randHash(1, 0) == 0x6f0b28e6u);
    CHECK(randHash(12345, 7) == 0x5055ea85u);
    CHECK(randHash(0xDEADBEEFu, -3) == 0x395e68d5u);
    CHECK(emitSeed(42, 10, 0) == 0x40c2044eu);
    CHECK(childSeed(emitSeed(42, 10, 0), 3) == 0x7bd7f761u);
    for (int32_t key = -100; key < 100; ++key) {
      const float r = randUnit(99, key);
      CHECK(r >= 0.0f);
      CHECK(r < 1.0f);
    }
  }

  TEST_CASE("the movement step") {
    MovementState s;
    s.speed = 1.0f;
    s.accel = 0.5f;
    s.maxSpeed = 2.0f;
    s.angle = 90.0f;
    for (int i = 0; i < 4; ++i) CHECK(stepMovement(s));
    CHECK(s.speed == 2.0f);
    CHECK(s.x == 0.0f);
    CHECK(s.y == 1.5f + 2.0f + 2.0f + 2.0f);

    MovementState c;
    c.cartesian = true;
    c.vx = 0.0f;
    c.vy = -3.0f;
    CHECK(stepMovement(c));
    CHECK(c.y == -3.0f);
    CHECK(c.speed == 3.0f);
    CHECK(c.angle == -90.0f);

    MovementState bad;
    bad.speed = INFINITY;
    CHECK_FALSE(stepMovement(bad));
  }

  TEST_CASE("compile errors") {
    CHECK(mentions(errorsOf("uniform float x;"), "test.bullet:1:1: a program starts with `bullet_type motion;`"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { SPEED = 1.0 }"), "test.bullet:2:29: expected ';'"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { POSITION = vec2(1.0) + vec3(1.0); }"),
                   "cannot combine vec2 and vec3"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { SPEED = 1.5 % 2.0; }"), "use mod()"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { SPED = 1.0; }"), "did you mean SPEED?"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { AGE = 1; }"), "AGE is read-only"));
    CHECK(mentions(errorsOf("bullet_type motion;\nuniform float u;\nvoid update() { u = 1.0; }"), "cannot assign to the uniform u"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { for (int i = 0; i < 65; i++) { SPEED += 1.0; } }"),
                   "at most 64 turns"));
    CHECK(mentions(errorsOf("bullet_type motion;\nfloat f(float x) { return f(x); }\nvoid update() { SPEED = f(1.0); }"),
                   "recursion"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid h() { at(5) { SPEED = 1.0; } }\nvoid update() { h(); }"),
                   "only allowed in hooks"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { break; }"), "inside a for"));
    CHECK(mentions(errorsOf("bullet_type motion;\nuniform float u;\nvoid update() { float u = 1.0; }"), "shadows a uniform"));
    CHECK(mentions(errorsOf("bullet_type motion;\nemit_limit 300;"), "emit_limit is from 1 to 256"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { LENGTH = 3.0; }"), "laser built-in"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { SPEED = \"x\"; }"), "a string is only a style name"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { SPEED = 1; int i = 1.5; }"), "the value of i is int, not float"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { while (true) {} }"), "'while' is reserved"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { if (SPEED = 1.0) {} }"), "use '=='"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { every(0) { SPEED = 1.0; } }"), "every needs a count above 0"));
    CHECK(mentions(errorsOf("bullet_type motion;\nstate float s;\nvoid update() { at(int(s)) { SPEED = 1.0; } }"),
                   "constants and uniforms only"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { emit(\"a\", POSITION, nope, 1.0, 0.0); }"), "unknown name 'nope'"));
    CHECK(mentions(errorsOf("bullet_type motion;\nfloat unused(float x) { return x + true; }"), "the right operand of + is"));
    CHECK(mentions(errorsOf("bullet_type motion;\nfloat f() { SPEED = 1.0; }\nvoid update() { SPEED = f(); }"), "returns no value"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { SPEED = SPEED.x; }"), "has no components"));
    CHECK(mentions(errorsOf("bullet_type motion;\nvoid update() { POSITION.xx = vec2(1.0); }"), "repeats a component"));

    // Errors are all reported, in source order, a helper's once however often it is called
    const std::vector<std::string> many = errorsOf(
      "bullet_type motion;\nfloat f() { return 1.0 + true; }\nvoid update() { SPEED = f() + f(); AGE = 3; }");
    REQUIRE(many.size() == 2);
    CHECK(many[0].starts_with("test.bullet:2:"));
    CHECK(many[1].starts_with("test.bullet:3:"));
  }

  TEST_CASE("the specification's examples compile") {
    compile(R"(bullet_type motion;
uniform int turn_at = 60;
uniform float spin : group;
state float base_angle;
void spawn() { base_angle = ANGLE; }
void update() {
    SPEED = max(SPEED - 0.1, 1.0);
    ANGLE += spin;
    at(turn_at) {
        SPEED = 3.0;
        ANGLE = angle_to(POSITION, PLAYER_POSITION);
    }
})");
    const CompiledProgram full = compile(R"(bullet_type motion;
program split = "split.bullet";
const int ARMS = 5;
uniform float turn_at = 60.0;
uniform float spin : group;
uniform style child_style = "rice_s.blue";
state vec2 home;
float wobble(float t) { return sin(t * 6.0) * 2.0; }
void spawn()  { home = POSITION; }
void update() { ANGLE += wobble(AGE) + spin; }
void graze()  { COLOR = vec3(1.0, 0.5, 0.5); }
void leave()  { DELETE = true; })");
    CHECK(full.children.size() == 1);
    CHECK(full.styleNames == std::vector<std::string>{"rice_s.blue"});
    CHECK(full.hook(Hook::Graze).present);
    compile(R"(bullet_type motion;
program shard = "shard.bullet";
uniform style shard_style = "rice_s.red";
uniform int   split_at = 45;
void update() {
    SPEED = approach(SPEED, 0.0, 0.08);
    at(split_at) {
        emit_shape(shard_style, POSITION, shard, 2.0, ANGLE, 12, 360.0);
        DELETE = true;
    }
})");
    compile(R"(bullet_type motion;
uniform float max_turn = 6.0;
void update() {
    if (HAS_ENEMY) {
        ANGLE += clamp(angle_diff(ANGLE, angle_to(POSITION, NEAREST_ENEMY)), -max_turn, max_turn);
    }
})");
    compile("bullet_type laser;\nvoid update() { LENGTH += GROW; WARNING = AGE < 30; }");
  }

  TEST_CASE("constant expressions fold") {
    const CompiledProgram p = compile("bullet_type motion;\nconst float X = sin(30.0) * 4.0;\nvoid update() { ACCEL = X + float(3 / 2); }");
    const HookCode &update = p.hook(Hook::Update);
    CHECK(countOps(update, Op::FSin) == 0);
    CHECK(countOps(update, Op::FAdd) == 0);
    REQUIRE(countOps(update, Op::Const) == 1);
    CHECK(update.code[0].imm == std::bit_cast<uint32_t>(3.0f));
    CHECK(update.registers == 1);
  }

  TEST_CASE("a program steers its bullets") {
    const CompiledProgram p = compile(R"(bullet_type motion;
uniform int turn_at = 3;
uniform float spin : group;
state float base_angle;
void spawn() { base_angle = ANGLE + 1.0; }
void update() {
    SPEED = max(SPEED - 0.5, 1.0);
    ANGLE += spin;
    at(turn_at) { SPEED = 9.0; }
})");
    Bullets bullets(p, 3);
    bullets.group[0] = std::bit_cast<uint32_t>(2.0f);
    for (size_t i = 0; i < 3; ++i) {
      bullets.set(Column::Speed, i, 3.0f);
      bullets.set(Column::Angle, i, 10.0f * static_cast<float>(i));
    }
    bullets.frame();
    CHECK(bullets.stateF(0, 1) == 11.0f);
    CHECK(bullets.get(Column::Speed, 0) == 2.5f);
    CHECK(bullets.get(Column::Angle, 2) == 22.0f);
    // VELOCITY follows SPEED and ANGLE
    CHECK(bullets.get(Column::VelocityX, 0) == math::cosDeg(2.0f) * 2.5f);
    CHECK(bullets.get(Column::VelocityY, 0) == math::sinDeg(2.0f) * 2.5f);
    bullets.frame();
    bullets.frame();
    CHECK(bullets.get(Column::Speed, 0) == 1.5f);
    bullets.frame(); // AGE 3
    CHECK(bullets.get(Column::Speed, 0) == 9.0f);
    CHECK(bullets.get(Column::Angle, 0) == 8.0f);
    CHECK(bullets.stateF(0, 1) == 11.0f); // spawn ran once
  }

  TEST_CASE("branches run per bullet") {
    const CompiledProgram p = compile(R"(bullet_type motion;
void update() {
    if (INDEX % 3 == 0) {
        SPEED = 1.0;
    } else if (INDEX % 3 == 1) {
        SPEED = 2.0;
    } else {
        SPEED = 3.0;
    }
    ALPHA = INDEX > 400 ? 0.5 : 0.25;
    every(2, 1) { SCALE = 2.0; }
    between(0, 1) { SPIN = 5.0; }
})");
    // More bullets than one block, run through a row list in reverse
    const size_t n = 700;
    Bullets bullets(p, n);
    std::vector<uint32_t> rows;
    for (size_t i = n; i-- > 0;) rows.push_back(static_cast<uint32_t>(i));
    bullets.run(Hook::Update, rows.data(), rows.size());
    for (size_t i = 0; i < n; ++i) {
      CHECK(bullets.get(Column::Speed, i) == static_cast<float>(i % 3 + 1));
      CHECK(bullets.get(Column::Alpha, i) == (i > 400 ? 0.5f : 0.25f));
      CHECK(bullets.get(Column::Scale, i) == 1.0f);
      CHECK(bullets.get(Column::Spin, i) == 5.0f);
    }
    for (size_t i = 0; i < n; ++i) bullets.setI(Column::Age, i, static_cast<int32_t>(i % 4));
    bullets.run(Hook::Update);
    for (size_t i = 0; i < n; ++i) {
      const int age = static_cast<int>(i % 4);
      CHECK(bullets.get(Column::Scale, i) == (age == 1 || age == 3 ? 2.0f : 1.0f));
    }
  }

  TEST_CASE("helpers, early returns and loops") {
    const CompiledProgram p = compile(R"(bullet_type motion;
state float total;
float pick(int i) {
    if (i == 0) { return 10.0; }
    if (i == 1) { return 20.0; }
    return 30.0;
}
void bump() { total += 1.0; }
void update() {
    SPEED = pick(INDEX);
    for (int k = 0; k < 10; k++) {
        if (k == INDEX + 2) { break; }
        if (k % 2 == 1) { continue; }
        bump();
    }
    if (INDEX == 2) { return; }
    ACCEL = 1.0;
})");
    Bullets bullets(p, 4);
    bullets.run(Hook::Update);
    CHECK(bullets.get(Column::Speed, 0) == 10.0f);
    CHECK(bullets.get(Column::Speed, 1) == 20.0f);
    CHECK(bullets.get(Column::Speed, 2) == 30.0f);
    CHECK(bullets.get(Column::Speed, 3) == 30.0f);
    // k runs 0 .. INDEX+1; even k bump
    CHECK(bullets.stateF(0, 0) == 1.0f); // k = 0 (1 stops)
    CHECK(bullets.stateF(0, 1) == 2.0f); // k = 0, 2
    CHECK(bullets.stateF(0, 2) == 2.0f); // k = 0, 2
    CHECK(bullets.stateF(0, 3) == 3.0f); // k = 0, 2, 4
    CHECK(bullets.get(Column::Accel, 0) == 1.0f);
    CHECK(bullets.get(Column::Accel, 2) == 0.0f);
    CHECK(bullets.get(Column::Accel, 3) == 1.0f);
  }

  TEST_CASE("logical operators skip a helper's writes") {
    const CompiledProgram p = compile(R"(bullet_type motion;
state int calls;
bool touch() { calls++; return true; }
void update() {
    bool both = INDEX == 1 && touch();
    bool either = INDEX == 1 || touch();
    float t = INDEX == 0 ? (touch() ? 4.0 : 5.0) : 6.0;
    DELETE = both;
    SCALE = t;
    GRAZEABLE = either;
})");
    Bullets bullets(p, 2);
    bullets.run(Hook::Update);
    CHECK(static_cast<int32_t>(bullets.state[0][0]) == 2); // || and ?:
    CHECK(static_cast<int32_t>(bullets.state[0][1]) == 1); // && only
    CHECK(bullets.getI(Column::Delete, 1) == 1);
    CHECK(bullets.getI(Column::Delete, 0) == 0);
    CHECK(bullets.get(Column::Scale, 0) == 4.0f);
    CHECK(bullets.get(Column::Scale, 1) == 6.0f);
    CHECK(bullets.getI(Column::Grazeable, 0) == 1);
  }

  TEST_CASE("built-ins, velocity, enemies and randomness") {
    const CompiledProgram p = compile(R"(bullet_type motion;
void update() {
    if (INDEX == 0) { VELOCITY = vec2(0.0, 2.0); }
    if (INDEX == 1) { POSITION = ORIGIN + dir(90.0) * 10.0; SPEED = 0.0; }
    if (INDEX == 2) { POSITION = NEAREST_ENEMY; }
    if (INDEX == 3) { COLOR.gb = vec2(0.5, 0.25); ALPHA = rand(5); }
    if (INDEX == 4) { POSITION = PLAYER_POSITION + PLAYFIELD; SCALE = float(FRAME); }
})");
    Bullets bullets(p, 5);
    bullets.set(Column::OriginX, 1, 3.0f);
    bullets.set(Column::OriginY, 1, 4.0f);
    bullets.set(Column::PositionX, 2, 10.0f);
    bullets.enemies = {100.0f, 0.0f, 12.0f, 1.0f, 8.0f, -1.0f};
    bullets.global(Global::PlayerX, 1.0f);
    bullets.global(Global::PlayerY, 2.0f);
    bullets.global(Global::PlayfieldWidth, 384.0f);
    bullets.global(Global::PlayfieldHeight, 448.0f);
    bullets.globalI(Global::Frame, 77);
    bullets.run(Hook::Update);
    CHECK(bullets.get(Column::Speed, 0) == 2.0f);
    CHECK(bullets.get(Column::Angle, 0) == 90.0f);
    CHECK(bullets.getI(Column::MoveMode, 0) == 1);
    CHECK(bullets.get(Column::PositionX, 1) == 3.0f);
    CHECK(bullets.get(Column::PositionY, 1) == 14.0f);
    CHECK(bullets.getI(Column::MoveMode, 1) == 0);
    CHECK(bullets.get(Column::PositionX, 2) == 12.0f); // ties: the enemy made first
    CHECK(bullets.get(Column::PositionY, 2) == 1.0f);
    CHECK(bullets.get(Column::ColorG, 3) == 0.5f);
    CHECK(bullets.get(Column::ColorB, 3) == 0.25f);
    CHECK(bullets.get(Column::Alpha, 3) == randUnit(1003, 5));
    CHECK(bullets.get(Column::PositionX, 4) == 385.0f);
    CHECK(bullets.get(Column::Scale, 4) == 77.0f);
    CHECK(p.usesEnemies);
  }

  TEST_CASE("emits come out in order, under the limit") {
    const CompiledProgram p = compile(R"(bullet_type motion;
program child = "child.bullet";
emit_limit 40;
void update() {
    emit_shape("ball", POSITION, child, 2.0, 90.0, 4, 360.0);
    emit(STYLE, POSITION + vec2(1.0, 0.0), self, 1.0, float(INDEX), 7, 2.5);
    if (INDEX == 1) { emit_shape("ball", POSITION, none, 1.0, 0.0, 40, 360.0); }
}
uniform int a;
uniform float b;)");
    Bullets bullets(p, 3);
    bullets.run(Hook::Update);
    REQUIRE(bullets.emits.size() == 6);
    for (size_t i = 0; i < 6; ++i) {
      const EmitRequest &request = bullets.emits[i];
      CHECK(request.bullet == i / 2);
      CHECK(request.order == i);
      CHECK(request.count == (i % 2 == 0 ? 4 : 1));
    }
    const EmitRequest &self = bullets.emits[1];
    CHECK(self.program == programSelf);
    CHECK(self.style == 7);
    CHECK(self.x == 1.0f);
    CHECK(self.uniformCount == 2);
    CHECK(self.uniforms[0] == 7u);
    CHECK(self.uniforms[1] == std::bit_cast<uint32_t>(2.5f));
    CHECK(bullets.emits[0].style == 100);
    CHECK(bullets.emits[0].program == 0);
    CHECK(bullets.emits[0].seed == emitSeed(1000, 0, 0));
    CHECK(bullets.emits[1].seed == emitSeed(1000, 0, 4));
    CHECK(bullets.diagnostics.droppedEmits == 40);
    CHECK(emitAngle(bullets.emits[0], 1) == 180.0f);

    std::vector<uint32_t> row(static_cast<size_t>(p.batchSlots));
    p.fillDefaults(row.data(), false, bullets.styles, 7);
    p.applyEmitUniforms(row.data(), self.uniformCount, self.uniforms.data());
    CHECK(row[0] == 7u);
    CHECK(row[1] == std::bit_cast<uint32_t>(2.5f));
  }

  TEST_CASE("the library links programs") {
    std::map<std::string, std::string> files{
      {"game/a.bullet", "bullet_type motion;\nprogram b = \"sub/b.bullet\";\nvoid update() { emit(STYLE, POSITION, b, 1.0, 0.0, 3, 2); }"},
      {"game/sub/b.bullet", "bullet_type motion;\nprogram a = \"a.bullet\";\nuniform float speed;\nuniform float turn;\nvoid update() { SPEED = speed; }"},
      {"game/bad.bullet", "bullet_type motion;\nprogram b = \"sub/b.bullet\";\nvoid update() { emit(STYLE, POSITION, b, 1.0, 0.0, true); }"},
      {"game/missing.bullet", "bullet_type motion;\nprogram m = \"nowhere.bullet\";"},
      {"game/styles.bullet", "bullet_type motion;\nuniform style s = \"ball\";\nvoid update() { set_style(\"rice\"); }"},
    };
    ProgramLibrary library(
      [&](const std::string &path) -> std::optional<std::string> {
        const auto found = files.find(path);
        if (found == files.end()) return std::nullopt;
        return found->second;
      },
      "game");
    std::vector<Diagnostic> errors;
    const std::optional<int> a = library.load("a.bullet", errors);
    for (const Diagnostic &error : errors) MESSAGE(error.format());
    REQUIRE(a.has_value());
    // b names a.bullet beside it first (game/sub/a.bullet does not exist), then in the game folder: a cycle
    const int b = library.childIds(*a)[0];
    CHECK(library.childIds(b)[0] == *a);
    CHECK(library.program(*a).emits[0].intToFloatLanes == 0b11);
    CHECK(library.load("a.bullet", errors) == a);
    CHECK(library.size() == 2);

    errors.clear();
    CHECK_FALSE(library.load("bad.bullet", errors).has_value());
    CHECK(mentions([&] {
      std::vector<std::string> m;
      for (const Diagnostic &e : errors) m.push_back(e.format());
      return m;
    }(), "the uniform speed of b is float, not bool"));

    errors.clear();
    CHECK_FALSE(library.load("missing.bullet", errors).has_value());
    REQUIRE_FALSE(errors.empty());
    CHECK(errors[0].message.find("does not exist") != std::string::npos);

    errors.clear();
    const std::optional<int> styled = library.load("styles.bullet", errors);
    REQUIRE(styled.has_value());
    const auto resolver = [](const std::string &name) -> std::optional<int32_t> {
      if (name == "ball") return 5;
      return std::nullopt;
    };
    CHECK_FALSE(library.resolveStyles(*styled, resolver, errors).has_value());
    CHECK(errors.back().message == "the style 'rice' is not loaded");

    errors.clear();
    const std::optional<int> inline1 = library.loadSource("bullet_type motion;\nvoid update() { SPEED = 1.0; }", errors);
    const std::optional<int> inline2 = library.loadSource("bullet_type motion;\nvoid update() { SPEED = 1.0; }", errors);
    REQUIRE(inline1.has_value());
    CHECK(inline1 == inline2);

    // Hot reload: a new id, the old one keeps its code
    const uint64_t oldHash = library.program(b).hash;
    files["game/sub/b.bullet"] = "bullet_type motion;\nuniform float speed;\nuniform float turn;\nvoid update() { SPEED = speed * 2.0; }";
    library.invalidate("game/sub/b.bullet");
    const std::optional<int> reloaded = library.load("sub/b.bullet", errors);
    REQUIRE(reloaded.has_value());
    CHECK(*reloaded != b);
    CHECK(library.program(b).hash == oldHash);
    CHECK(library.program(*reloaded).hash != oldHash);
  }

  TEST_CASE("the hash follows the code") {
    const CompiledProgram x = compile("bullet_type motion;\nvoid update() { SPEED = 1.0; }");
    const CompiledProgram y = compile("bullet_type motion;\n// a comment\nvoid update() {\n  SPEED = 1.0;\n}");
    const CompiledProgram z = compile("bullet_type motion;\nvoid update() { SPEED = 2.0; }");
    CHECK(x.hash == y.hash);
    CHECK(x.hash != z.hash);
  }
}

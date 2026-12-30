// What covers what within a draw layer: the sort of a sub-layer by DrawKey, and the ranks script::DrawSequence gives the objects scripts make.
#include <doctest/doctest.h>

#include "danmakufu/graphics/RenderLayer.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/script/DrawSequence.hpp"
#include "danmakufu/script/ScriptObject.hpp"

using namespace danmakufu;

namespace {
class FakeRenderObject final : public RenderObject {
public:
  FakeRenderObject() = default;
  explicit FakeRenderObject(const DrawKey &key) { drawKey = key; }

  void record(const RenderContext &) override {}

protected:
  const Rc<Program> &defaultShader() const override {
    static const Rc<Program> none;
    return none;
  }
};

// Objects named by letter, made in alphabetical order. order() is how they are drawn, back to front.
struct Scene {
  script::DrawSequence sequence;
  Array<script::ObjectBase, 4> objects;
  script::ObjectBase &a = objects[0], &b = objects[1], &c = objects[2], &d = objects[3];
  Vec<script::ObjectBase *> all;

  Scene() {
    for (script::ObjectBase &obj : objects) {
      sequence.add(obj);
      all.push_back(&obj);
    }
  }

  String order() const {
    Vec<script::ObjectBase *> sorted = all;
    ranges::stable_sort(sorted, {}, [](const script::ObjectBase *obj) { return obj->GetDrawKey(); });
    String names;
    for (const script::ObjectBase *obj : sorted) names += static_cast<char>('a' + (obj - objects.data()));
    return names;
  }
};

void drawOrder(script::ObjectBase &obj, const double order) { obj.SetDrawKey({.order = order, .rank = obj.GetDrawKey().rank}); }
} // namespace

TEST_CASE("draw order: a sub-layer is sorted by order, then rank, then as it was queued") {
  FakeRenderObject front{{.order = 1.0, .rank = 1.0}}, first{{.rank = 2.0}}, second{{.rank = 3.0}}, back{{.order = -1.0, .rank = 4.0}};
  FakeRenderObject bullets, items; // (what the engine draws has no rank)
  SubLayer sub;
  for (FakeRenderObject *obj : {&front, &first, &second, &back, &bullets, &items}) sub.add(*obj);
  CHECK(sub.unsorted);
  sub.sort();
  CHECK_FALSE(sub.unsorted);
  CHECK(sub.queue == Vec<RenderObject *>{&back, &first, &second, &bullets, &items, &front});
}

TEST_CASE("draw order: a sub-layer nobody reordered needs no sort") {
  FakeRenderObject first{{.rank = 1.0}}, second{{.rank = 2.0}}, glyph{{.rank = 2.0}}, bullets, items;
  SubLayer sub;
  for (FakeRenderObject *obj : {&first, &second, &glyph, &bullets, &items}) sub.add(*obj);
  CHECK_FALSE(sub.unsorted);

  sub.add(first);
  CHECK(sub.unsorted);
  sub.clear();
  CHECK_FALSE(sub.unsorted);
}

TEST_CASE("draw order: creation order until something is moved, and a higher order is in front") {
  Scene s;
  CHECK(s.order() == "abcd");
  drawOrder(s.a, 1.0);
  CHECK(s.order() == "bcda");
  drawOrder(s.d, -0.5);
  CHECK(s.order() == "dbca");
  drawOrder(s.a, 0.0);
  drawOrder(s.d, 0.0);
  CHECK(s.order() == "abcd");
}

TEST_CASE("draw order: to the front and to the back") {
  Scene s;
  s.sequence.bringToFront(s.a, s.all);
  CHECK(s.order() == "bcda");
  s.sequence.bringToFront(s.b, s.all);
  CHECK(s.order() == "cdab");
  s.sequence.sendToBack(s.d, s.all);
  CHECK(s.order() == "dcab");
  s.sequence.sendToBack(s.a, s.all);
  CHECK(s.order() == "adcb");

  // They pass a drawOrder set by hand, and nobody else's changes
  drawOrder(s.c, 5.0);
  s.sequence.bringToFront(s.a, s.all);
  CHECK(s.order() == "dbca");
  CHECK(s.a.GetDrawKey().order == 5.0);
  drawOrder(s.d, -3.0);
  s.sequence.sendToBack(s.b, s.all);
  CHECK(s.order() == "bdca");
  CHECK(s.b.GetDrawKey().order == -3.0);
  CHECK(s.c.GetDrawKey().order == 5.0);
}

TEST_CASE("draw order: front and back are of the object's own layer") {
  Scene s;
  s.c.SetRenderSubLayer(60);
  drawOrder(s.c, 9.0);
  s.d.SetRenderLayer(RenderLayer::Stage);
  drawOrder(s.d, -9.0);
  s.sequence.bringToFront(s.a, s.all);
  CHECK(s.a.GetDrawKey().order == 0.0);
  s.sequence.sendToBack(s.a, s.all);
  CHECK(s.a.GetDrawKey().order == 0.0);
}

TEST_CASE("draw order: next to another object") {
  Scene s;
  s.sequence.bringInFrontOf(s.d, s.a, s.all);
  CHECK(s.order() == "adbc");
  s.sequence.bringInFrontOf(s.b, s.a, s.all); // the last one placed is the nearest
  CHECK(s.order() == "abdc");
  s.sequence.sendBehind(s.c, s.a, s.all);
  CHECK(s.order() == "cabd");
  s.sequence.sendBehind(s.d, s.b, s.all);
  CHECK(s.order() == "cadb");
  s.sequence.bringInFrontOf(s.c, s.b, s.all); // past the last one
  CHECK(s.order() == "adbc");
  s.sequence.bringInFrontOf(s.a, s.a, s.all);
  CHECK(s.order() == "adbc");
}

TEST_CASE("draw order: going next to an object joins its layer and its order") {
  Scene s;
  s.a.SetRenderLayer(RenderLayer::Stage);
  s.a.SetRenderSubLayer(10);
  drawOrder(s.a, 2.0);
  s.sequence.sendBehind(s.d, s.a, s.all);
  CHECK(s.d.GetRenderLayer() == RenderLayer::Stage);
  CHECK(s.d.GetRenderSubLayer() == 10);
  CHECK(s.d.GetDrawKey().order == 2.0);
  CHECK(s.order() == "bcda");
}

TEST_CASE("draw order: the room between two objects never runs out") {
  Scene s;
  for (int i = 0; i < 500; ++i) { // halving a gap takes some fifty turns to use it up
    s.sequence.bringInFrontOf(i % 2 ? s.c : s.d, s.a, s.all);
    REQUIRE(s.order() == (i % 2 ? "acdb" : i == 0 ? "adbc" : "adcb"));
  }
  for (int i = 0; i < 500; ++i) {
    s.sequence.sendBehind(i % 2 ? s.c : s.d, s.b, s.all);
    REQUIRE(s.order() == (i % 2 ? "adcb" : "acdb"));
  }

  // Objects made afterwards are still in front, and those sent back behind
  script::ObjectBase late;
  s.sequence.add(late);
  for (const script::ObjectBase *obj : s.all) CHECK(late.GetDrawKey() > obj->GetDrawKey());
  s.sequence.sendToBack(s.b, s.all);
  CHECK(s.order().front() == 'b');
}

// The order sub-layers are drawn in (graphics/LayerOrder.hpp): the engine's own by number, defined ones where they were put.
#include <doctest/doctest.h>

#include "danmakufu/graphics/LayerOrder.hpp"

using namespace danmakufu;

namespace {
Vec<int> ids(const Span<const u16> range) { return {range.begin(), range.end()}; }
} // namespace

TEST_CASE("layer order: the engine's own are in the order of their numbers") {
  const LayerOrder order;
  REQUIRE(order.all().size() == LayerOrder::ENGINE_COUNT);
  CHECK(ranges::is_sorted(order.all()));
  CHECK(ids(order.range(28, 31)) == Vec<int>{28, 29, 30, 31});
  CHECK(ids(order.range(50, 50)) == Vec<int>{50});
  CHECK(order.range(0, LayerOrder::OPEN_END).size() == LayerOrder::SCRIPT_TOP + 1);
}

TEST_CASE("layer order: a defined one goes right next to its reference") {
  LayerOrder order;
  CHECK(order.insert(128, 50, true));
  CHECK(order.insert(129, 50, true));
  CHECK(order.insert(130, 50, false));
  CHECK(order.insert(131, 128, true));
  CHECK(ids(order.range(49, 51)) == Vec<int>{49, 130, 50, 129, 128, 131, 51});
  CHECK(ids(order.range(129, 128)) == Vec<int>{129, 128});
  CHECK(order.range(128, 129).empty()); // the wrong way round
  CHECK(order.neighbours(129) == Array<Option<u16>, 2>{u16{50}, u16{128}});

  // Above the highest one scripts know: still part of "everything", unlike what the engine keeps for itself above it
  CHECK(order.insert(132, LayerOrder::SCRIPT_TOP, true));
  CHECK(order.range(0, LayerOrder::OPEN_END).back() == 132);

  // Said again, it moves
  CHECK(order.insert(132, 50, false));
  CHECK(ids(order.range(130, 50)) == Vec<int>{130, 132, 50});

  order.reset();
  CHECK(order.all().size() == LayerOrder::ENGINE_COUNT);
}

TEST_CASE("layer order: what does not exist changes nothing") {
  LayerOrder order;
  CHECK_FALSE(order.insert(50, 60, true)); // the engine's own stay
  CHECK_FALSE(order.insert(128, 200, true));
  CHECK_FALSE(order.insert(128, 128, true));
  CHECK(order.all().size() == LayerOrder::ENGINE_COUNT);
  CHECK(order.range(200, LayerOrder::OPEN_END).empty());
  CHECK(order.range(0, 200).empty());
  CHECK(order.neighbours(0) == Array<Option<u16>, 2>{std::nullopt, u16{1}});
}

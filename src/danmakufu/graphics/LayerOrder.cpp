#include "danmakufu/graphics/LayerOrder.hpp"

using namespace danmakufu;

void LayerOrder::reset() {
  mIds.resize(ENGINE_COUNT);
  for (u16 i = 0; i < ENGINE_COUNT; ++i) mIds[i] = i;
}

size_t LayerOrder::find(const int id) const { return static_cast<size_t>(ranges::find(mIds, id) - mIds.begin()); }

bool LayerOrder::insert(const u16 id, const u16 reference, const bool above) {
  if (id < ENGINE_COUNT || id == reference || find(reference) == mIds.size()) return false;

  std::erase(mIds, id);
  mIds.insert(mIds.begin() + static_cast<ptrdiff_t>(find(reference) + (above ? 1 : 0)), id);
  return true;
}

Span<const u16> LayerOrder::range(const int low, const int high) const {
  const size_t first = find(low);
  const size_t end = high == OPEN_END ? find(SCRIPT_TOP + 1) : find(high) + 1;
  if (first >= end || end > mIds.size()) return {};
  return Span<const u16>{mIds}.subspan(first, end - first);
}

Array<Option<u16>, 2> LayerOrder::neighbours(const u16 id) const {
  Array<Option<u16>, 2> found;
  const size_t at = find(id);
  if (at == mIds.size()) return found;
  if (at > 0) found[0] = mIds[at - 1];
  if (at + 1 < mIds.size()) found[1] = mIds[at + 1];
  return found;
}

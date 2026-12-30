#pragma once

#include <functional>

namespace danmakufu::stage {
//****************************************************************************
// Event / EventQueue
//	What the stage tells the scripts about: a shot of the player hit something, the player grazed, an item was picked
//	up ... The gameplay code pushes plain records here while it runs; the managed host drains the queue once per frame
//	(Stg_DrainEvents, Scripting/Interop/StageInterop.hpp) and turns them into calls on the running script and player.
//
//	The layout is part of the interop contract: the Luau bindings read it field for field (tools/gen_bindings.py, Event).
//****************************************************************************
enum class EventType : uint16_t {
  // An enemy shot was removed. a = shot data id; x/y = where it was.
  ShotDeleteImmediate = 1,
  ShotDeleteFade,
  ShotDeleteToItem,

  // A shot of the player ended (it hit something, or ran out of life). objectId = the shot, a = shot data id,
  // b = the object it hit (-1 when none), hitType = that object's TypeObject; x/y = where it was.
  PlayerShotDeleted,

  // The player grazed a shot. objectId = the shot; x/y = where it was.
  Graze,

  // The player was hit by an object (b = its id, -1 when unknown; hitType = its TypeObject).
  PlayerHit,
  PlayerShootdown,
  PlayerRebirth,
  PlayerSpell,

  // An item was touched. objectId = the item, a = ItemType.
  ItemGet,
  // An item's collection mode changed. objectId = the item, a = ItemType, b = CollectType, value = the parameter.
  ItemCollect,
  // An item was cancelled (b = CancelType).
  ItemCancel,
};

struct Event {
  EventType type{};
  // The TypeObject of the object b, where b is one (0 otherwise). Recorded with the event: that object may be gone by the time
  // the script hears of it.
  uint16_t hitType{0};
  int32_t objectId{-1};
  int32_t a{0};
  int32_t b{0};
  float x{0.f};
  float y{0.f};
  float value{0.f};
};
static_assert(sizeof(Event) == 28, "Event is read field by field by the generated script bindings");

// What is about to happen to the player. Unlike an event, which tells the scripts afterwards, this asks them on the spot
// (through StageController::DecidePlayer): they may cancel it or change what it costs.
struct PlayerDecision {
  // The numbers are part of the contract with the managed host (HostEntry.DecidePlayer) and framework.lua
  enum class Kind : int32_t {
    Hitting,  // something touched the player
    Missing,  // the deathbomb window ran out; cost = lives
    Bombing,  // the bomb key (or a script) calls a bomb; cost = bombs
  };
  static constexpr size_t KIND_COUNT = 3;
  static constexpr double CANCELLED = -1; // the answer instead of a cost

  Kind kind{};
  int32_t hitObject{-1}; // Hitting: what touched it, -1 when unknown
  uint16_t hitType{0};   // its TypeObject
  double cost{0};        // what it costs unless a script says otherwise
};

using PlayerDecider = std::function<double(const PlayerDecision &)>;

class EventQueue {
  // A script that never drains the queue must not grow it without bound
  static constexpr size_t MAX_PENDING = 1U << 16;

  Vec<Event> mEvents;

public:
  void push(const Event &event) {
    if (mEvents.size() < MAX_PENDING) mEvents.push_back(event);
  }

  [[nodiscard]] size_t size() const { return mEvents.size(); }

  void clear() { mEvents.clear(); }

  // Moves up to `capacity` events (oldest first) into `out`; returns how many.
  size_t drain(Event *out, const size_t capacity) {
    const size_t count = std::min(capacity, mEvents.size());
    std::copy_n(mEvents.begin(), count, out);
    mEvents.erase(mEvents.begin(), mEvents.begin() + static_cast<ptrdiff_t>(count));
    return count;
  }
};
} // namespace danmakufu::stage

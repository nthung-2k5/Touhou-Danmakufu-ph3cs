
#include "DnhCommon.hpp"
#include "DnhGcLibImpl.hpp"
#include "DnhScript.hpp"

#include "Core/Types.hpp"

// EDirectInput's own inner enum (KEY_INVALID/KEY_LEFT/.../VK_USER_ID_PLAYER) mirrored what's now
// the real, live VirtualKey enum (Core/Types.hpp) - same values, just declared unscoped so they
// implicitly converted to the int/int64_t constant() overloads below. VirtualKey is a scoped enum
// (enum class), so each site needs an explicit cast where EDirectInput:: used to convert for free.
namespace {
constexpr int VK(VirtualKey key) { return static_cast<int>(key); }
} // namespace

//*******************************************************************
// DnhScript
//*******************************************************************
static const Vec<constant> dnhConstant = {
    // Oops! All virtual keys!
    constant("KEY_INVALID", VK(VirtualKey::KEY_INVALID)),

    constant("VK_LEFT", VK(VirtualKey::KEY_LEFT)),
    constant("VK_RIGHT", VK(VirtualKey::KEY_RIGHT)),
    constant("VK_UP", VK(VirtualKey::KEY_UP)),
    constant("VK_DOWN", VK(VirtualKey::KEY_DOWN)),
    constant("VK_SHOT", VK(VirtualKey::KEY_SHOT)),
    constant("VK_BOMB", VK(VirtualKey::KEY_BOMB)),
    constant("VK_SPEL", VK(VirtualKey::KEY_BOMB)),
    constant("VK_SLOWMOVE", VK(VirtualKey::KEY_SLOWMOVE)),
    constant("VK_USER1", VK(VirtualKey::KEY_USER1)),
    constant("VK_USER2", VK(VirtualKey::KEY_USER2)),
    constant("VK_OK", VK(VirtualKey::KEY_OK)),
    constant("VK_CANCE", VK(VirtualKey::KEY_CANCEL)),
    constant("VK_PAUSE", VK(VirtualKey::KEY_PAUSE)),

    constant("VK_USER_ID_STAGE", VK(VirtualKey::VK_USER_ID_STAGE)),
    constant("VK_USER_ID_PLAYER", VK(VirtualKey::VK_USER_ID_PLAYER)),
};

DnhScript::DnhScript() { _AddConstant(&dnhConstant); }

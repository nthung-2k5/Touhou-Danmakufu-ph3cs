#pragma once

#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/input/Input.hpp"

namespace danmakufu {
// Bridges DnhConfiguration's key bindings into the Input singleton. Input's virtual-key map is empty
// until this runs - menus, the stage player and Player.GetKeyState all read virtual keys.
inline void applyInputBindings() {
  Input &input = Input::instance();
  input.clearKeyMap();
  for (const VirtualKey key : {
         VirtualKey::KEY_LEFT, VirtualKey::KEY_RIGHT, VirtualKey::KEY_UP, VirtualKey::KEY_DOWN, VirtualKey::KEY_OK,
         VirtualKey::KEY_CANCEL, VirtualKey::KEY_SHOT, VirtualKey::KEY_BOMB, VirtualKey::KEY_SLOWMOVE,
         VirtualKey::KEY_USER1, VirtualKey::KEY_USER2, VirtualKey::KEY_PAUSE,
       }) {
    if (const Rc<InputMapping> mapping = DnhConfiguration::instance().getVirtualKey(key)) input.addKeyMap(key, mapping);
  }
}
} // namespace danmakufu

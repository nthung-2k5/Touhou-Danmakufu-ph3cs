#pragma once

#include <glm/vec2.hpp>

namespace danmakufu {
//****************************************************************************
// MouseSteering
//	Lets the mouse move the player while a stage is running - and only then: a package's own title or menu screens never have a
//	player, so they are left alone.
//
//	The mouse does not move the player. Each frame it presses the player's arrow keys (and Slow, Bomb) the way a hand on the
//	keyboard would (Input::applySyntheticKeys), so the player walks to the cursor at its own speed, pause and replays need nothing
//	of their own (a recording takes the key presses), and the scripts see ordinary keys.
//
//	  - It steers once the mouse has moved (not from where it happened to rest when the stage began) and stops as soon as an arrow
//	    key is pressed, to start again at the next movement of the mouse.
//	  - The left button is Bomb, from the first frame. (There is no mouse button for Shot: the keyboard's does it.)
//	  - The right button turns the whole mouse control off and on again, for the rest of the run: off, the cursor is the ordinary
//	    one and the mouse does nothing in the stage.
//	  - While steering is possible the cursor is kept inside the window and hidden; the pause menu, the focus going away and the end
//	    of the stage give it back.
//
//	Off unless the configuration (mouseControl) says otherwise. Called once per frame by StageScene, after Input::update() and before
//	Input::replayAdvance().
//****************************************************************************
class MouseSteering final {
  friend class Engine; // the one owner: engine().mouseSteering()

  MouseSteering() = default;

  bool mCaptured{false};
  bool mEnabled{true};                // the right button's switch (the setting itself is the configuration's)
  bool mSteering{false};              // the mouse has moved since the stage began (or since the keyboard last took over)
  Option<glm::vec2> mLastMouse;       // where it was when last looked at

  void capture(bool wanted);

public:
  void update();

  // The stage is gone (or about to be): the cursor and the mouse state go back to normal.
  void release();

  [[nodiscard]] bool isCaptured() const { return mCaptured; }
  [[nodiscard]] bool isSteering() const { return mSteering; }
};
} // namespace danmakufu

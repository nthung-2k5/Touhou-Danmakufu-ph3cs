#pragma once

#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/scene/Label.hpp"
#include "danmakufu/scene/Menu.hpp"
#include "danmakufu/scene/Scene.hpp"
#include "danmakufu/scene/ScriptCatalog.hpp"

namespace danmakufu {
// What the scenes remember between each other (legacy SystemInformation::lastTitleSelectedIndex_ and friends).
struct SceneMemory {
  int titleIndex{0};
  ScriptFilter filter{ScriptFilter::All};
  String directory{ScriptCatalog::ROOT}; // folder shown by the last select screen
  String selectedKey;                    // ScriptEntry::key() of the last chosen script / folder
  String lastPlayerKey;                  // the player script chosen last (the player select puts the cursor on it)
};

SceneMemory &sceneMemory();

// A static full-screen picture used as a screen background.
class Backdrop {
  Rc<Texture> mTexture;
  Box<Sprite2D> mSprite;

public:
  explicit Backdrop(const String &path);

  void enqueue();
};

//****************************************************************************
// TitleScene
//	The "Touhou Danmakufu ph3sX" menu: All / Single / Plural / Stage / Package / Directory / Quit.
//****************************************************************************
class TitleScene final : public Scene {
  Backdrop mBackground{"resource/img/System_Title_Background.png"};
  MenuCursor mMenu{7, false};
  Vec<Label> mItems;

public:
  TitleScene();

  void update() override;
};
} // namespace danmakufu

#pragma once

#include "danmakufu/scene/Label.hpp"
#include "danmakufu/scene/Menu.hpp"
#include "danmakufu/scene/Scene.hpp"
#include "danmakufu/scene/ScriptCatalog.hpp"
#include "danmakufu/scene/TitleScene.hpp"

namespace danmakufu {
//****************************************************************************
// PlayerSelectScene
//	"Player select (Page:1/1)": the player scripts a script can be played with (its own #Player list, or all of
//	them), five to a page, with the highlighted one's picture, path and text (legacy ScriptSelectScene.cpp). OK starts
//	the stage with that player, Cancel goes back to the "Play" menu of the script list.
//****************************************************************************
class PlayerSelectScene final : public Scene {
  Backdrop mBackground{"resource/img/System_ScriptSelect_Background.png"};

  ScriptEntry mScript;
  ScriptCatalog mCatalog{ScriptFilter::Player, ScriptCatalog::ROOT, true};
  Vec<ScriptEntry> mPlayers; // the catalog entries this script offers
  MenuCursor mMenu{5, true};

  Box<Label> mHeader;
  Box<Label> mLoading;
  Vec<Label> mRows;
  Box<Label> mInfoPath;
  Box<Label> mInfoText;

  Rc<Texture> mImage;
  String mImagePath;
  Box<Sprite2D> mImageSprite;

  bool mBuilt{false};
  int mBuiltPage{-1};
  int mBuiltSelection{-2};

  void rebuildPage();
  void rebuildInfo();

public:
  explicit PlayerSelectScene(ScriptEntry script);

  void update() override;
};
} // namespace danmakufu

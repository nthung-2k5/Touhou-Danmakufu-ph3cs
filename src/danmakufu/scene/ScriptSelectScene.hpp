#pragma once

#include "danmakufu/scene/Label.hpp"
#include "danmakufu/scene/Menu.hpp"
#include "danmakufu/scene/Scene.hpp"
#include "danmakufu/scene/ScriptCatalog.hpp"
#include "danmakufu/scene/TitleScene.hpp"

namespace danmakufu {
//****************************************************************************
// ScriptSelectScene
//	"Script select (All, Page:1/3)": the paged list of scripts / folders found by ScriptCatalog, with the
//	selected one's path, type, text and preview image underneath (legacy ScriptSelectScene.cpp). OK on a
//	script starts it (StageScene), OK on a folder enters it (Directory mode), Cancel goes up / back to the title.
//****************************************************************************
class ScriptSelectScene final : public Scene {
  Backdrop mBackground{"resource/img/System_ScriptSelect_Background.png"};

  ScriptFilter mFilter;
  String mDirectory;
  String mWantedKey; // entry to put the cursor on once the scan finishes

  ScriptCatalog mCatalog;
  MenuCursor mMenu{10, true};

  // header + current page rows + info block; rebuilt when the page / selection changes
  Box<Label> mHeader;
  Box<Label> mDirectoryLine;
  Box<Label> mLoading;
  Vec<Label> mRows;
  Box<Label> mInfoPath;
  Box<Label> mInfoType;
  Box<Label> mInfoText;

  // The "Play" menu that opens over the dimmed list once a script is chosen
  bool mPlayType{false};
  bool mPlayIfOnlyScript{false}; // open the Play menu once the scan finds exactly one script
  MenuCursor mPlayMenu{10, true};
  Box<Label> mPlayLabel;

  Rc<Texture> mPreview;
  String mPreviewPath;
  Box<Sprite2D> mPreviewSprite;

  bool mBuilt{false};
  int mBuiltPage{-1};
  int mBuiltSelection{-2};

  void rebuildPage();
  void rebuildInfo();
  void updatePreview(const ScriptEntry *entry);

public:
  // playIfOnlyScript: when the folder turns out to hold exactly one script, put the cursor on it with its Play menu open (the
  // first screen of `dotnet run`, which starts the engine on a script project's output folder).
  ScriptSelectScene(
    ScriptFilter filter, String directory, String wantedKey = {}, bool openPlayType = false, bool playIfOnlyScript = false
  );

  void update() override;
};
} // namespace danmakufu

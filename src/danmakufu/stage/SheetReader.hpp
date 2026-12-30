#pragma once

#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/stage/ItemKind.hpp"

namespace danmakufu::stage {
// Shot and item sheets: the TOML files that name the graphics of a texture by id. docs/scripting/reference/shot-item-sheets.md
// describes every key.
//
//   image = "./shots.png"
//   delay = { id = 1, color = [255, 128, 128] }
//
//   [shot.Needle]
//   id = 1
//   rect = [0, 0, 16, 16]
//
// This is only the reading: no engine, no texture. A sheet with anything wrong in it is refused as a whole, with the line.

struct SheetFrame {
  int time = 1; // game frames it is shown
  irect rect;   // in texture pixels
};

struct ShotSheet {
  struct Shot {
    int id = 0;
    Vec<SheetFrame> frames;
    bool animated = false; // given by `frames`, not `rect`
    BlendMode render = BlendMode::ALPHA;
    int alpha = 255;
    Option<int> delayId; // what the shot itself says; unset: the sheet's
    Option<ArgbColor> delayColor;
    Option<BlendMode> delayRender;
    Vec<geometry::Circle> circles; // with no hit area in the sheet: the default circle
    Vec<geometry::RoundedBox> boxes;
    double angularVelocityMin = 0; // radians
    double angularVelocityMax = 0;
    bool fixedAngle = false;
  };

  String image; // as written
  Option<int> delayId;
  Option<ArgbColor> delayColor;
  Vec<Shot> shots; // by id

  static bool parse(Str text, ShotSheet &out, String *error);
};

struct ItemSheet {
  struct Item {
    int id = 0;
    Vec<SheetFrame> frames;
    bool animated = false;
    BlendMode render = BlendMode::ALPHA;
    int alpha = 255;
    Option<irect> out;
    ItemKind kind;
  };

  String image;
  Vec<Item> items; // by id

  static bool parse(Str text, ItemSheet &out, String *error);
};
} // namespace danmakufu::stage

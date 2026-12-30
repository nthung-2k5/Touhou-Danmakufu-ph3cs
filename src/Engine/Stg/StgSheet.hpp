#pragma once

#include "Geometry/Shapes.hpp"
#include "Core/Types.hpp"
#include "Stg/StgItemKind.hpp"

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
namespace danmakufu::stg {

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
    Option<D3DCOLOR> delayColor;
    Option<BlendMode> delayRender;
    Vec<geometry::Circle> circles; // with no hit area in the sheet: the default circle
    Vec<geometry::RoundedBox> boxes;
    double angularVelocityMin = 0; // radians
    double angularVelocityMax = 0;
    bool fixedAngle = false;
  };

  String image; // as written
  Option<int> delayId;
  Option<D3DCOLOR> delayColor;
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
    StgItemKind kind;
  };

  String image;
  Vec<Item> items; // by id

  static bool parse(Str text, ItemSheet &out, String *error);
};

} // namespace danmakufu::stg

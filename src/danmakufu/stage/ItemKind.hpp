#pragma once

#include "danmakufu/graphics/ArgbColor.hpp"

namespace danmakufu::stage {
enum class ItemType {
  OneUp = -256 * 256,
  OneUpSmall,
  Spell,
  SpellSmall,
  Power,
  PowerSmall,
  Point,
  PointSmall,

  ScoreText, // Default score text objects
  Bonus,     // Default bullet cancel items

  User = 0,
};

// The kinds of data/game/resource/stg/DefaultItems.toml. An item of one has that ItemType's number for its image id too. (ScoreText is no
// kind of a sheet: the engine draws it.)
constexpr bool isBuiltInItem(const int id) {
  return id >= static_cast<int>(ItemType::OneUp) && id <= static_cast<int>(ItemType::Bonus) && id != static_cast<int>(ItemType::ScoreText);
}

enum class ItemMoveType {
  None,
  ToPosition, // Move to the specified target position
  Down,       // Downwards, default
  ToPlayer,   // Yeet to player
  ScoreText,  // Yeet to player but score
};

// What a kind of item does and how it is drawn, beyond its pictures: the optional keys of [item.<name>] in a sheet. An item whose sheet
// says nothing, or which has none, goes by these defaults.
struct ItemKind {
  using MoveType = ItemMoveType;

  float scale{1.f};                // scale: of both pictures, before the scale a script gives the item
  ArgbColor outColor{0xffffffff};   // out_color: multiplies the `out` picture
  Option<float> outY;              // out_y: where the middle of the `out` picture is drawn; unset: against the top edge
  Option<float> outFrom;           // out_from: the `out` picture shows from this y up; unset: once the item is out of sight
  MoveType startMove{MoveType::ToPosition}; // start_move
  bool addScore{true};             // add_score: picking it up adds its score
  bool scoreText{true};            // score_text: and floats that score up
  bool getEvent{true};             // get_event: and raises ItemGet
  bool awardOnPlayerDown{false};   // on_player_down = award: picked up on the spot when the player is hit
  double bonusBase{0};             // bonus_score = (base, per graze): its score when a cleared shot leaves it
  double bonusPerGraze{0};
};
} // namespace danmakufu::stage

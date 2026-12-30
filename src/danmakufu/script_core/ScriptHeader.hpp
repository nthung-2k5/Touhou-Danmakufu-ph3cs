#pragma once

namespace danmakufu {
// What a script file is for. The numbers are the catalog's (scene/ScriptCatalog.hpp ScriptKind) and the managed ScriptType's.
enum class ScriptHeaderKind : u8 { Single = 0, Plural = 1, Stage = 2, Package = 3, Player = 4 };

// The metadata a script file declares about itself, the equivalent of the old #TouhouDanmakufu[..] #Title[..] header.
struct ScriptHeader {
  ScriptHeaderKind kind{ScriptHeaderKind::Single};
  String id;    // stable id; defaults to the file's name without its extension
  String title; // shown in the script list; scripts without one are not listed
  String text;  // description under the list
  String image; // preview image; "./x" is relative to the script's folder, anything else to the executable
  String replayName;
  String background;
  String system;
  bool stage{true};     // runs on the STG stage (default player, HUD ...); false for scripts that manage themselves
  bool customHud{false}; // draws its own counters and boss gauges
  bool hidden{false};    // not listed on the script-select screen (a stage only its package plays)
  Vec<String> players;   // player scripts it offers, empty = the default list
};

// Reads the header block at the top of a script's source - lines of the form
//
//	--@kind stage
//	--@title Some title, spaces and all
//
// Blank lines and ordinary "--" comments may be mixed in; the block ends at the first line that is neither. A directive is
// "--@<key> <value to the end of the line>". Keys: kind (single|plural|stage|package|player - required), id, title, text,
// image, replayName, background, system, stage (true|false), customHud (true|false), hidden (true|false), players (comma
// separated). Unknown keys are ignored so newer scripts still list on older engines.
//
// The script is only read, never run, so listing a folder of scripts is safe and cheap. Nothing is returned when there is no
// "kind": a file without one is a library, not a script.
[[nodiscard]] Option<ScriptHeader> parseScriptHeader(Str source, Str defaultId);

// One record of the catalog table the script-select screen reads (see scene/ScriptCatalog.cpp): `path` and `entry` identify the
// script, then the fields of `header`. Separator characters inside a value are dropped.
[[nodiscard]] String serializeCatalogRecord(Str path, Str entry, const ScriptHeader &header);
} // namespace danmakufu

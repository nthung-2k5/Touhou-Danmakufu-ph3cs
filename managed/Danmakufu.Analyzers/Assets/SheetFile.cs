using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Text;

namespace Danmakufu.Analyzers.Assets;

/// <summary>One graphic of a sheet that has a name: <c>ShotData { id = 3 name = Needle ... }</c>. <c>Look</c> says what it is like.</summary>
internal readonly record struct SheetEntry(string Name, int Id, int Line, string Look);

/// <summary>A part of the sheet's picture that the graphic <c>Id</c> shows, as the sheet gives it.</summary>
internal readonly record struct SheetRect(int Id, int Left, int Top, int Right, int Bottom, int Line);

/// <summary>A key the engine skips, where it is first used, and in how many places in all.</summary>
internal readonly record struct SheetUnknownKey(string Key, string Block, int Line, int Count);

/// <summary>An id given to a second graphic: the engine keeps the later one.</summary>
internal readonly record struct SheetRepeatedId(int Id, int FirstLine, int Line);

/// <summary>A graphic with a name but no usable id, which the engine skips.</summary>
internal readonly record struct SheetMissingId(string Name, int Line);

/// <summary>
/// A shot or item sheet (<c>ShotData { ... }</c> / <c>ItemData { ... }</c> blocks, as LoadEnemyShotData, LoadPlayerShotData and
/// LoadItemData read them). The engine skips keys it does not know, so a block may carry a <c>name</c> (a word or a string): each
/// named graphic becomes a constant holding its id. The rest of what is read here is for the constants' comments and the warnings.
/// </summary>
internal sealed record SheetFile(
    bool IsSheet,
    string? Image,
    EquatableArray<SheetEntry> Entries,
    EquatableArray<SheetRect> Rects,
    EquatableArray<SheetUnknownKey> UnknownKeys,
    EquatableArray<SheetRepeatedId> RepeatedIds,
    EquatableArray<SheetMissingId> MissingIds)
{
    public static readonly SheetFile NotASheet = new(false, null, EquatableArray<SheetEntry>.Empty, EquatableArray<SheetRect>.Empty,
        EquatableArray<SheetUnknownKey>.Empty, EquatableArray<SheetRepeatedId>.Empty, EquatableArray<SheetMissingId>.Empty);

    // The keys the engine reads: AddShotDataList, _ScanShot and _ScanAnimation (Stg/StgShot.cpp), and the same of Stg/StgItem.cpp.
    // `name` is this generator's.
    private const string TopLevel = "the sheet";
    private const string Animation = "AnimationData";
    private static readonly HashSet<string> ShotSheetKeys = ["shot_image", "delay_id", "delay_color"];
    private static readonly HashSet<string> ItemSheetKeys = ["item_image"];
    private static readonly HashSet<string> ShotKeys =
    [
        "id", "name", "rect", "delay_id", "delay_color", "collision", "collision_capsule", "collision_rect", "render", "delay_render",
        "alpha", "angular_velocity", "fixed_angle", Animation,
    ];
    private static readonly HashSet<string> ItemKeys = 
    [
        "id", "name", "rect", "out", "render", "alpha", "scale", "out_color", "out_y", "out_from", "start_move", "add_score", "score_text",
        "get_event", "on_player_down", "bonus_score", Animation,
    ];
    private static readonly HashSet<string> AnimationKeys = ["animation_data"];

    private enum Kind { Word, Number, Text, Symbol }

    private readonly record struct Token(Kind Kind, string Text, int Line);

    public static SheetFile Parse(string text) => new Reader(Tokenize(text)).Read();

    private sealed class Reader(List<Token> tokens)
    {
        private int _at;
        private string? _image;
        private readonly List<SheetEntry> _entries = [];
        private readonly List<SheetRect> _rects = [];
        private readonly List<SheetUnknownKey> _unknown = [];
        private readonly List<SheetRepeatedId> _repeated = [];
        private readonly List<SheetMissingId> _missing = [];
        private readonly Dictionary<int, int> _lineOfId = [];

        private bool IsSymbol(int at, string symbol) => at < tokens.Count && tokens[at].Kind == Kind.Symbol && tokens[at].Text == symbol;

        public SheetFile Read()
        {
            var topLevel = new List<Token>();
            string? first = null;
            while (_at < tokens.Count)
            {
                Token t = tokens[_at];
                if (t.Kind == Kind.Word && t.Text is "ShotData" or "ItemData" && IsSymbol(_at + 1, "{"))
                {
                    first ??= t.Text;
                    _at += 2;
                    ReadBlock(t.Text == "ShotData", t.Line);
                }
                else if (t.Kind == Kind.Word && IsSymbol(_at + 1, "="))
                {
                    topLevel.Add(t);
                    _at += 2;
                    List<string> value = ReadValue();
                    if (t.Text is "shot_image" or "item_image" && value.Count == 1) _image = value[0];
                }
                else _at++;
            }
            if (first is null) return NotASheet;

            foreach (Token key in topLevel)
            {
                if (!(first == "ShotData" ? ShotSheetKeys : ItemSheetKeys).Contains(key.Text)) AddUnknown(key, TopLevel);
            }
            return new SheetFile(true, _image, new(_entries.ToArray()), new(_rects.ToArray()),
                new(_unknown.OrderBy(k => k.Line).ToArray()), new(_repeated.ToArray()), new(_missing.ToArray()));
        }

        // One warning per key: a sheet made for another version of Danmakufu may have the same one in every block
        private void AddUnknown(Token key, string block)
        {
            int known = _unknown.FindIndex(k => k.Key == key.Text && k.Block == block);
            if (known < 0) _unknown.Add(new SheetUnknownKey(key.Text, block, key.Line, 1));
            else _unknown[known] = _unknown[known] with { Count = _unknown[known].Count + 1 };
        }

        // What follows a `=`, as Scanner::GetArgumentList reads it: one token, or a list in parentheses; `rand(a, b)` gives its numbers
        private List<string> ReadValue()
        {
            var values = new List<string>();
            if (_at < tokens.Count && tokens[_at].Kind == Kind.Word && tokens[_at].Text == "rand" && IsSymbol(_at + 1, "(")) _at++;
            if (!IsSymbol(_at, "("))
            {
                if (_at < tokens.Count && tokens[_at].Text is not ("{" or "}")) values.Add(tokens[_at++].Text);
                return values;
            }
            var value = new StringBuilder();
            for (_at++; _at < tokens.Count && !IsSymbol(_at, "{") && !IsSymbol(_at, "}"); _at++)
            {
                bool end = IsSymbol(_at, ")");
                if (!end && !IsSymbol(_at, ","))
                {
                    value.Append(tokens[_at].Text);
                    continue;
                }
                if (value.Length > 0) values.Add(value.ToString());
                value.Clear();
                if (!end) continue;
                _at++;
                break;
            }
            return values;
        }

        private void ReadBlock(bool isShot, int blockLine)
        {
            int? id = null;
            int idLine = blockLine;
            string? name = null;
            int nameLine = 0;
            string blend = "ALPHA";
            var pictures = new List<(int[]? Rect, int Line)>(); // null: not plain numbers
            (int[]? Rect, int Line)? outside = null;
            var hits = new List<string>();

            while (_at < tokens.Count && !IsSymbol(_at, "}"))
            {
                Token key = tokens[_at++];
                if (key.Kind != Kind.Word) continue;
                bool opens = IsSymbol(_at, "{");
                if (!opens && !IsSymbol(_at, "=")) continue;
                if (!(isShot ? ShotKeys : ItemKeys).Contains(key.Text)) AddUnknown(key, isShot ? "ShotData" : "ItemData");
                _at++;

                if (opens)
                {
                    List<(int[]?, int)> frames = ReadNested(key.Text == Animation);
                    if (key.Text == Animation) pictures = frames;
                    continue;
                }

                Kind kind = _at < tokens.Count ? tokens[_at].Kind : Kind.Symbol;
                List<string> value = ReadValue();
                switch (key.Text)
                {
                    case "id" when kind == Kind.Number && value.Count == 1
                        && int.TryParse(value[0], NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out int parsed):
                        id = parsed;
                        idLine = key.Line;
                        break;
                    case "name" when kind is Kind.Word or Kind.Text && value.Count == 1 && value[0].Length > 0:
                        name = value[0];
                        nameLine = key.Line;
                        break;
                    case "rect":
                        pictures = [(Whole(value, 0), key.Line)];
                        break;
                    case "out" when !isShot:
                        outside = (Whole(value, 0), key.Line);
                        break;
                    case "render" when value.Count == 1:
                        blend = value[0] switch
                        {
                            "ADD" => "ADD_RGB",
                            "ADD_RGB" or "ADD_ARGB" or "MULTIPLY" or "SUBTRACT" or "SHADOW" or "ALPHA_INV" => value[0],
                            _ => "ALPHA", // as the engine takes any other word
                        };
                        break;
                    case "collision" when isShot:
                        hits.Add(value.Count switch
                        {
                            1 => "hit circle of radius " + value[0],
                            3 => $"hit circle of radius {value[0]} at ({value[1]}, {value[2]})",
                            _ => "hit circle",
                        });
                        break;
                    case "collision_capsule" when isShot:
                        hits.Add(value.Count == 5 ? "hit capsule of radius " + value[0] : "hit capsule");
                        break;
                    case "collision_rect" when isShot:
                        hits.Add(value.Count >= 2 ? $"hit rectangle of {value[0]} x {value[1]}" : "hit rectangle");
                        break;
                }
            }
            _at++; // the }

            // An item sheet may give the built-in items (Stg/StgItem.hpp, isBuiltInItem) another look
            if (id is not >= 0 && (isShot || id is not (>= -65536 and <= -65527 and not -65528)))
            {
                if (name is not null) _missing.Add(new SheetMissingId(name, nameLine));
                return;
            }

            if (_lineOfId.TryGetValue(id.Value, out int firstLine)) _repeated.Add(new SheetRepeatedId(id.Value, firstLine, idLine));
            else _lineOfId[id.Value] = idLine;

            foreach ((int[]? rect, int line) in outside is { } o ? pictures.Append(o) : pictures)
            {
                if (rect is not null) _rects.Add(new SheetRect(id.Value, rect[0], rect[1], rect[2], rect[3], line));
            }

            if (name is not null) _entries.Add(new SheetEntry(name, id.Value, nameLine, Look(isShot, pictures, blend, hits)));
        }

        // A block in a block, after its {: the pictures of an AnimationData
        private List<(int[]?, int)> ReadNested(bool isAnimation)
        {
            var frames = new List<(int[]?, int)>();
            int depth = 1;
            while (_at < tokens.Count)
            {
                Token t = tokens[_at++];
                if (t.Kind == Kind.Symbol && t.Text == "{") depth++;
                else if (t.Kind == Kind.Symbol && t.Text == "}")
                {
                    if (--depth == 0) break;
                }
                else if (isAnimation && depth == 1 && t.Kind == Kind.Word && IsSymbol(_at, "="))
                {
                    _at++;
                    List<string> value = ReadValue();
                    if (AnimationKeys.Contains(t.Text)) frames.Add((Whole(value, 1), t.Line));
                    else AddUnknown(t, Animation);
                }
            }
            return frames;
        }

        // Four whole numbers of a list (a fraction is cut off, as the engine does); null if they are not four plain numbers
        private static int[]? Whole(List<string> values, int from)
        {
            if (values.Count < from + 4) return null;
            var result = new int[4];
            for (int i = 0; i < 4; i++)
            {
                if (!double.TryParse(values[from + i], NumberStyles.Float, CultureInfo.InvariantCulture, out double value)
                    || Math.Abs(value) > int.MaxValue) return null;
                result[i] = (int)value;
            }
            return result;
        }

        private static string Look(bool isShot, List<(int[]? Rect, int Line)> pictures, string blend, List<string> hits)
        {
            var parts = new List<string>();
            int smaller = 0;
            bool known = true;
            if (pictures.Count == 0) parts.Add("no picture");
            else if (pictures[0].Rect is { } rect)
            {
                int width = Math.Abs(rect[2] - rect[0]), height = Math.Abs(rect[3] - rect[1]);
                smaller = Math.Min(width, height);
                parts.Add($"{width} x {height}");
            }
            else known = false;
            if (pictures.Count > 1) parts.Add(pictures.Count + " frames");
            parts.Add(blend);
            if (isShot && hits.Count > 0) parts.AddRange(hits);
            else if (isShot && known)
            {
                double radius = pictures.Count == 0 ? 0 : smaller / 3.0 - 3; // _ScanShot
                parts.Add("default hit circle of radius " + radius.ToString("0.##", CultureInfo.InvariantCulture));
            }
            return string.Join(", ", parts);
        }
    }

    // Words, numbers, "strings" and single symbols; // and /* */ comments are skipped
    private static List<Token> Tokenize(string text)
    {
        var tokens = new List<Token>();
        int line = 1;
        int i = 0;
        while (i < text.Length)
        {
            char c = text[i];
            if (c == '\n')
            {
                line++;
                i++;
            }
            else if (char.IsWhiteSpace(c) || c == '\uFEFF')
            {
                i++;
            }
            else if (c == '/' && i + 1 < text.Length && text[i + 1] == '/')
            {
                while (i < text.Length && text[i] != '\n') i++;
            }
            else if (c == '/' && i + 1 < text.Length && text[i + 1] == '*')
            {
                i += 2;
                while (i < text.Length && !(text[i] == '*' && i + 1 < text.Length && text[i + 1] == '/'))
                {
                    if (text[i] == '\n') line++;
                    i++;
                }
                i += 2;
            }
            else if (c == '"')
            {
                var sb = new StringBuilder();
                int start = line;
                i++;
                while (i < text.Length && text[i] != '"')
                {
                    if (text[i] == '\\' && i + 1 < text.Length) i++;
                    if (text[i] == '\n') line++;
                    sb.Append(text[i]);
                    i++;
                }
                i++;
                tokens.Add(new Token(Kind.Text, sb.ToString(), start));
            }
            else if (char.IsLetter(c) || c == '_')
            {
                int start = i;
                while (i < text.Length && (char.IsLetterOrDigit(text[i]) || text[i] == '_')) i++;
                tokens.Add(new Token(Kind.Word, text.Substring(start, i - start), line));
            }
            else if (char.IsDigit(c) || (c is '-' or '+') && i + 1 < text.Length && char.IsDigit(text[i + 1]))
            {
                int start = i;
                i++;
                while (i < text.Length && (char.IsDigit(text[i]) || text[i] == '.')) i++;
                tokens.Add(new Token(Kind.Number, text.Substring(start, i - start), line));
            }
            else
            {
                tokens.Add(new Token(Kind.Symbol, c.ToString(), line));
                i++;
            }
        }
        return tokens;
    }
}

using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Text.RegularExpressions;

namespace Danmakufu.Analyzers.Assets;

/// <summary>One graphic of a sheet that has a name: <c>[shot.Needle]</c>. <c>Look</c> says what it is like.</summary>
internal readonly record struct SheetEntry(string Name, int Id, int Line, string Look);

/// <summary>A part of the sheet's picture that the graphic <c>Id</c> shows, as the sheet gives it.</summary>
internal readonly record struct SheetRect(int Id, int Left, int Top, int Right, int Bottom, int Line);

/// <summary>A key the engine does not know, where it is first used, and in how many places in all.</summary>
internal readonly record struct SheetUnknownKey(string Key, string Block, int Line, int Count);

/// <summary>An id given to a second graphic.</summary>
internal readonly record struct SheetRepeatedId(int Id, int FirstLine, int Line);

/// <summary>A graphic without an id the engine takes.</summary>
internal readonly record struct SheetMissingId(string Name, int Line);

/// <summary>Anything else the engine refuses the sheet for.</summary>
internal readonly record struct SheetProblem(int Line, string Message);

/// <summary>
/// A shot or item sheet: a .toml file with <c>[shot.Name]</c> or <c>[item.Name]</c> tables, as LoadEnemyShotData, LoadPlayerShotData
/// and LoadItemData read them (the engine's reader is Stage/SheetReader.cpp; this one keeps to its rules). Each graphic with a name becomes a
/// constant holding its id. The rest of what is read here is for the constants' comments and the warnings.
/// </summary>
internal sealed record SheetFile(
    string? Image,
    EquatableArray<SheetEntry> Entries,
    EquatableArray<SheetRect> Rects,
    EquatableArray<SheetUnknownKey> UnknownKeys,
    EquatableArray<SheetRepeatedId> RepeatedIds,
    EquatableArray<SheetMissingId> MissingIds,
    EquatableArray<SheetProblem> Problems)
{
    private static readonly Regex Header = new(@"^[ \t]*\[[ \t]*(?:shot|item)[ \t]*\.", RegexOptions.Multiline);
    private static readonly Regex OldBlock = new(@"\b(?:ShotData|ItemData)\s*\{");
    private static readonly Regex OldImage = new(@"\b(?:shot|item)_image\s*=");

    /// <summary>A sheet in the format of ph3 (<c>ShotData { ... }</c>), which the engine no longer reads.</summary>
    public static bool IsOldSheet(string text) => OldBlock.IsMatch(text) && OldImage.IsMatch(text);

    /// <summary>The sheet, or null if the TOML file is something else.</summary>
    public static SheetFile? Parse(string text) => Header.IsMatch(text) ? new Reader().Read(text) : null;

    private static readonly string[] Blends = ["ALPHA", "ADD", "ADD_RGB", "ADD_ARGB", "MULTIPLY", "SUBTRACT", "SHADOW", "ALPHA_INV"];
    private static readonly string[] Moves = ["TO_POSITION", "DOWN", "TO_PLAYER", "NONE"];
    private static readonly string[] PlayerDown = ["keep", "award"];

    private sealed class Reader
    {
        private readonly List<SheetEntry> _entries = [];
        private readonly List<SheetRect> _rects = [];
        private readonly List<SheetUnknownKey> _unknown = [];
        private readonly List<SheetRepeatedId> _repeated = [];
        private readonly List<SheetMissingId> _missing = [];
        private readonly List<SheetProblem> _problems = [];
        private readonly Dictionary<int, int> _lineOfId = [];

        public SheetFile Read(string text)
        {
            TomlTable root = TomlReader.Read(text, out TomlError? error);
            if (error is { } e) Wrong(e.Line, e.Message);

            bool isShot = root["shot"] is not null;
            if (isShot && root["item"] is { } items) Wrong(items.Line, "a sheet has [shot.<name>] or [item.<name>] tables, not both");

            string? image = null;
            foreach (TomlEntry entry in root.Entries)
            {
                switch (entry.Key)
                {
                    case "shot" or "item":
                        break;
                    case "image":
                        if (entry.Value is TomlString { Value.Length: > 0 } path) image = path.Value;
                        else Wrong(entry.Line, "image is the path of a picture, in quotes");
                        break;
                    case "delay" when isShot:
                        ReadDelay(entry, "the sheet's delay", withRender: false);
                        break;
                    default:
                        AddUnknown(entry, isShot ? "a shot sheet" : "an item sheet");
                        break;
                }
            }
            if (image is null && error is null && root["image"] is null) Wrong(1, "the sheet names no picture: image = \"./file.png\"");

            string kind = isShot ? "shot" : "item";
            if (root[kind] is TomlTable blocks)
            {
                foreach (TomlEntry block in blocks.Entries) ReadBlock(block, isShot, kind);
            }
            else if (root[kind] is { } other) Wrong(other.Line, $"write each {kind} as [{kind}.<name>]");

            return new SheetFile(image, new(_entries.ToArray()), new(_rects.ToArray()), new(_unknown.OrderBy(k => k.Line).ToArray()),
                new(_repeated.ToArray()), new(_missing.ToArray()), new(_problems.OrderBy(p => p.Line).ToArray()));
        }

        private void Wrong(int line, string message) => _problems.Add(new SheetProblem(line, message));

        // One warning per key: the same mistake may be in every block
        private void AddUnknown(TomlEntry entry, string block)
        {
            int known = _unknown.FindIndex(k => k.Key == entry.Key && k.Block == block);
            if (known < 0) _unknown.Add(new SheetUnknownKey(entry.Key, block, entry.Line, 1));
            else _unknown[known] = _unknown[known] with { Count = _unknown[known].Count + 1 };
        }

        // ---- Values: null, and a problem, if they are not what the engine takes

        private string? Word(TomlNode node, string key, string[] words)
        {
            if (node is TomlString text && words.Contains(text.Value)) return text.Value;
            Wrong(node.Line, $"{key} is one of {string.Join(", ", words.Select(w => $"\"{w}\""))}");
            return null;
        }

        private static bool IsWhole(TomlNode node, double least = int.MinValue, double most = int.MaxValue) =>
            node is TomlNumber { IsWhole: true } number && number.Value >= least && number.Value <= most;

        private static bool IsNumber(TomlNode? node) =>
            node is TomlNumber number && !double.IsNaN(number.Value) && !double.IsInfinity(number.Value);

        private void NeedWhole(TomlNode node, string key, int least, int most)
        {
            if (!IsWhole(node, least, most))
            {
                Wrong(node.Line, most == int.MaxValue ? $"{key} is a whole number, {least} or more" : $"{key} is a whole number from {least} to {most}");
            }
        }

        private void NeedNumber(TomlNode node, string key)
        {
            if (!IsNumber(node)) Wrong(node.Line, $"{key} is a number");
        }

        private void NeedBool(TomlNode node, string key)
        {
            if (node is not TomlBool) Wrong(node.Line, $"{key} is true or false");
        }

        private int[]? Rect(TomlNode node, string key)
        {
            if (node is TomlArray { Items.Count: 4 } list && list.Items.All(n => IsWhole(n)))
            {
                return list.Items.Select(n => (int)((TomlNumber)n).Value).ToArray();
            }
            Wrong(node.Line, $"{key} is a list of 4 whole numbers: [left, top, right, bottom]");
            return null;
        }

        private void NeedColor(TomlNode node, string key)
        {
            if (node is not TomlArray { Items.Count: 3 } list || !list.Items.All(n => IsWhole(n, 0, 255)))
            {
                Wrong(node.Line, $"{key} is a list of 3 whole numbers from 0 to 255: [red, green, blue]");
            }
        }

        private double[]? Point(TomlNode node, string key, string parts = "x, y")
        {
            if (node is TomlArray { Items.Count: 2 } list && list.Items.All(IsNumber))
            {
                return list.Items.Select(n => ((TomlNumber)n).Value).ToArray();
            }
            Wrong(node.Line, $"{key} is a list of 2 numbers: [{parts}]");
            return null;
        }

        // ---- Tables

        private void ReadDelay(TomlEntry delay, string where, bool withRender)
        {
            if (delay.Value is not TomlTable table)
            {
                Wrong(delay.Line, "delay is written { id = 1, color = [red, green, blue] }");
                return;
            }
            foreach (TomlEntry entry in table.Entries)
            {
                switch (entry.Key)
                {
                    case "id": NeedWhole(entry.Value, "id", -1, int.MaxValue); break;
                    case "color": NeedColor(entry.Value, "color"); break;
                    case "render" when withRender: Word(entry.Value, "render", Blends); break;
                    default: AddUnknown(entry, where); break;
                }
            }
        }

        private void ReadBlock(TomlEntry block, bool isShot, string kind)
        {
            string where = kind + "." + block.Key;
            if (block.Value is not TomlTable table)
            {
                Wrong(block.Line, $"write each {kind} as [{kind}.<name>]");
                return;
            }

            string blend = "ALPHA";
            int[]? firstPicture = null;
            int pictures = 0;
            var rects = new List<(int[] Rect, int Line)>();
            var hits = new List<string>();

            void AddPicture(TomlNode node, string key)
            {
                int[]? rect = Rect(node, key);
                if (rect is not null) rects.Add((rect, node.Line));
                if (pictures++ == 0) firstPicture = rect;
            }

            foreach (TomlEntry entry in table.Entries)
            {
                TomlNode value = entry.Value;
                switch (entry.Key)
                {
                    case "id": break;
                    case "rect": AddPicture(value, "rect"); break;
                    case "frames": ReadFrames(entry, AddPicture); break;
                    case "render": blend = Word(value, "render", Blends) ?? blend; break;
                    case "alpha": NeedWhole(value, "alpha", 0, 255); break;

                    case "delay" when isShot: ReadDelay(entry, "a shot's delay", withRender: true); break;
                    case "angular_velocity" when isShot: ReadSpin(value); break;
                    case "fixed_angle" when isShot: NeedBool(value, "fixed_angle"); break;
                    case "collision" when isShot: ReadHitAreas(value, hits); break;

                    case "out" when !isShot:
                        if (Rect(value, "out") is { } outside) rects.Add((outside, value.Line));
                        break;
                    case "out_color" when !isShot: NeedColor(value, "out_color"); break;
                    case "scale" or "out_y" or "out_from" when !isShot: NeedNumber(value, entry.Key); break;
                    case "add_score" or "score_text" or "get_event" when !isShot: NeedBool(value, entry.Key); break;
                    case "start_move" when !isShot: Word(value, "start_move", Moves); break;
                    case "on_player_down" when !isShot: Word(value, "on_player_down", PlayerDown); break;
                    case "bonus_score" when !isShot: ReadBonus(entry); break;
                    default: AddUnknown(entry, isShot ? "a shot" : "an item"); break;
                }
            }
            if (table["rect"] is null == table["frames"] is null)
            {
                Wrong(block.Line, $"{where} needs either rect or frames{(table["rect"] is null ? "" : ", not both")}");
            }

            if (ReadId(block, table, isShot, where, out bool named) is not { } id) return;
            if (_lineOfId.TryGetValue(id, out int firstLine)) _repeated.Add(new SheetRepeatedId(id, firstLine, block.Line));
            else _lineOfId[id] = block.Line;

            foreach ((int[] rect, int line) in rects) _rects.Add(new SheetRect(id, rect[0], rect[1], rect[2], rect[3], line));
            if (named) _entries.Add(new SheetEntry(block.Key, id, block.Line, Look(isShot, firstPicture, pictures, blend, hits)));
        }

        // The table's name if it is a whole number, else its `id`
        private int? ReadId(TomlEntry block, TomlTable table, bool isShot, string where, out bool named)
        {
            TomlNode? given = table["id"];
            named = block.Key.StartsWith("+", StringComparison.Ordinal)
                || !int.TryParse(block.Key, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out int id);
            if (!named)
            {
                id = int.Parse(block.Key, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture);
                if (given is not null) Wrong(given.Line, $"{where} has its id in its name already");
            }
            else if (given is not null && IsWhole(given)) id = (int)((TomlNumber)given).Value;
            else
            {
                _missing.Add(new SheetMissingId(where, given?.Line ?? block.Line));
                return null;
            }

            // An item sheet may give the built-in items (Stage/ItemKind.hpp, isBuiltInItem) another look
            if (id >= 0 || !isShot && id is >= -65536 and <= -65527 and not -65528) return id;
            _missing.Add(new SheetMissingId(where, block.Line));
            return null;
        }

        private void ReadFrames(TomlEntry frames, Action<TomlNode, string> addPicture)
        {
            const string Example = "{ time = 4, rect = [left, top, right, bottom] }";
            if (frames.Value is not TomlArray { Items.Count: > 0 } list)
            {
                Wrong(frames.Line, $"frames is a list of {Example}");
                return;
            }
            foreach (TomlNode item in list.Items)
            {
                if (item is not TomlTable frame)
                {
                    Wrong(item.Line, $"a frame is written {Example}");
                    continue;
                }
                foreach (TomlEntry entry in frame.Entries)
                {
                    if (entry.Key == "time") NeedWhole(entry.Value, "time", 1, int.MaxValue);
                    else if (entry.Key == "rect") addPicture(entry.Value, "rect");
                    else AddUnknown(entry, "a frame");
                }
                Need(frame, "a frame", "time", "rect");
            }
        }

        private void Need(TomlTable table, string where, params string[] keys)
        {
            foreach (string key in keys)
            {
                if (table[key] is null) Wrong(table.Line, $"{where} needs {key}");
            }
        }

        private void ReadSpin(TomlNode node)
        {
            if (node is not TomlTable range)
            {
                if (!IsNumber(node)) Wrong(node.Line, "angular_velocity is a number, or { min = -3, max = 3 }");
                return;
            }
            foreach (TomlEntry entry in range.Entries)
            {
                if (entry.Key is "min" or "max") NeedNumber(entry.Value, entry.Key);
                else AddUnknown(entry, "angular_velocity");
            }
            Need(range, "angular_velocity", "min", "max");
        }

        private void ReadBonus(TomlEntry bonus)
        {
            if (bonus.Value is not TomlTable table)
            {
                Wrong(bonus.Line, "bonus_score is written { base = 300, per_graze = 0.25 }");
                return;
            }
            foreach (TomlEntry entry in table.Entries)
            {
                if (entry.Key is "base" or "per_graze") NeedNumber(entry.Value, entry.Key);
                else AddUnknown(entry, "bonus_score");
            }
        }

        private void ReadHitAreas(TomlNode node, List<string> hits)
        {
            if (node is not TomlArray { Items.Count: > 0 } list)
            {
                Wrong(node.Line, "collision is a list of hit areas, such as [ { circle = 3 } ]");
                return;
            }
            foreach (TomlNode item in list.Items)
            {
                if (item is not TomlTable area)
                {
                    Wrong(item.Line, "a hit area is written { circle = 3 }, { capsule = ... } or { rect = ... }");
                    continue;
                }
                if (area["circle"] is { } radius)
                {
                    ReadArea(area, "a circle", ["circle"], ["at"]);
                    double[]? at = area["at"] is TomlArray { Items.Count: 2 } where && where.Items.All(IsNumber) ? Point(where, "at") : null;
                    hits.Add($"hit circle of radius {Text(radius)}" + (at is null ? "" : $" at ({Text(at[0])}, {Text(at[1])})"));
                }
                else if (area["capsule"] is { } thickness)
                {
                    ReadArea(area, "a capsule", ["capsule"], ["from", "to"]);
                    Need(area, "a capsule", "from", "to");
                    hits.Add($"hit capsule of radius {Text(thickness)}");
                }
                else if (area["rect"] is { } size)
                {
                    ReadArea(area, "a hit rectangle", ["angle", "corner"], ["at"]);
                    hits.Add(Point(size, "rect", "width, height") is { } s ? $"hit rectangle of {Text(s[0])} x {Text(s[1])}" : "hit rectangle");
                }
                else Wrong(area.Line, "a hit area has one of circle, capsule and rect");
            }
        }

        private void ReadArea(TomlTable area, string where, string[] numbers, string[] points)
        {
            foreach (TomlEntry entry in area.Entries)
            {
                if (numbers.Contains(entry.Key)) NeedNumber(entry.Value, entry.Key);
                else if (points.Contains(entry.Key)) Point(entry.Value, entry.Key);
                else if (entry.Key != "rect" || where != "a hit rectangle") AddUnknown(entry, where);
            }
        }

        // ---- What a graphic is like

        private static string Text(double value) => value.ToString("0.###", CultureInfo.InvariantCulture);
        private static string Text(TomlNode node) => node is TomlNumber number ? Text(number.Value) : "?";

        private static string Look(bool isShot, int[]? picture, int pictures, string blend, List<string> hits)
        {
            var parts = new List<string>();
            int smaller = 0;
            if (picture is not null)
            {
                int width = Math.Abs(picture[2] - picture[0]), height = Math.Abs(picture[3] - picture[1]);
                smaller = Math.Min(width, height);
                parts.Add($"{width} x {height}");
            }
            if (pictures > 1) parts.Add(pictures + " frames");
            parts.Add(blend == "ADD" ? "ADD_RGB" : blend);
            if (isShot && hits.Count > 0) parts.AddRange(hits);
            else if (isShot && picture is not null)
            {
                parts.Add("default hit circle of radius " + (smaller / 3.0 - 3).ToString("0.##", CultureInfo.InvariantCulture)); // readShot
            }
            return string.Join(", ", parts);
        }
    }
}

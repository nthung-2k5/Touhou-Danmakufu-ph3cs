using System;
using System.Collections.Generic;
using System.Globalization;

namespace Danmakufu.Analyzers.Assets;

/// <summary>
/// What a sprite animation file (.anim) gives a script: its clip names and the names of the values its rules read that the
/// script sets. Parsed by the rules of AnimationAsset::parse (source/DnhExecutor/Stg/StgAnimation.cpp), so a file the engine
/// refuses is reported here with the same line and reason.
/// </summary>
internal sealed record AnimationFile(
    EquatableArray<string> Clips,
    EquatableArray<string> Values,
    string? Texture,
    int TextureLine,
    string? Error,
    int ErrorLine)
{
    // The values the stage gives every object itself (StgAnimation.cpp, the rule evaluation)
    private static readonly HashSet<string> Builtin = new(StringComparer.Ordinal) { "speed", "angle", "vx", "vy" };

    private static readonly HashSet<string> Keys = new(StringComparer.Ordinal)
    {
        "key.left", "key.right", "key.up", "key.down", "key.shot", "key.bomb", "key.focus",
    };

    private static readonly HashSet<string> Operators = new(StringComparer.Ordinal) { "==", "!=", "<", ">", "<=", ">=" };

    /// <summary>True for a name the stage fills in itself: the movement values and the player's keys.</summary>
    public static bool IsBuiltin(string name) => Builtin.Contains(name) || Keys.Contains(name);

    public static AnimationFile Parse(string text)
    {
        var frames = new List<string>();
        var clips = new List<string>();
        var values = new List<string>();
        var seenValues = new HashSet<string>(StringComparer.Ordinal);
        var pending = new List<(string Clip, int Line)>();
        string? texture = null;
        int textureLine = 0;
        int lineNumber = 0;

        AnimationFile Fail(string why, int line) =>
            new(EquatableArray<string>.Empty, EquatableArray<string>.Empty, texture, textureLine, why, line);

        foreach (string raw in text.Split('\n'))
        {
            ++lineNumber;
            string line = raw;
            int hash = line.IndexOf('#');
            if (hash >= 0) line = line.Substring(0, hash);
            string[] w = line.Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries);
            if (w.Length == 0) continue;

            switch (w[0])
            {
                case "texture":
                    if (w.Length != 2) return Fail("texture takes one file name", lineNumber);
                    texture = w[1];
                    textureLine = lineNumber;
                    break;

                case "frame":
                    if (w.Length != 6) return Fail("frame takes a name and four numbers: left top right bottom", lineNumber);
                    for (int i = 2; i < 6; i++)
                    {
                        if (!IsInteger(w[i])) return Fail("frame " + w[1] + ": left top right bottom must be whole numbers", lineNumber);
                    }
                    frames.Add(w[1]);
                    break;

                case "clip":
                {
                    if (w.Length < 3) return Fail("clip takes a name and at least one frame", lineNumber);
                    int frameCount = 0;
                    for (int i = 2; i < w.Length; i++)
                    {
                        if (w[i] == "rate")
                        {
                            if (i + 1 >= w.Length || !IsInteger(w[i + 1]) || int.Parse(w[i + 1], CultureInfo.InvariantCulture) < 1)
                                return Fail("rate takes a whole number, at least 1", lineNumber);
                            ++i;
                        }
                        else if (w[i] == "once")
                        {
                        }
                        else
                        {
                            if (!frames.Contains(w[i])) return Fail("clip " + w[1] + ": no frame named " + w[i] + " (frames come before the clips using them)", lineNumber);
                            frameCount++;
                        }
                    }
                    if (frameCount == 0) return Fail("clip " + w[1] + " has no frames", lineNumber);
                    if (!clips.Contains(w[1])) clips.Add(w[1]);
                    break;
                }

                case "when":
                {
                    int arrow = 0;
                    for (int i = 1; i < w.Length; i++)
                    {
                        if (w[i] == "->") arrow = i;
                    }
                    if (arrow == 0 || arrow + 2 != w.Length) return Fail("a rule is: when <condition> [and <condition>]... -> <clip>", lineNumber);

                    int conditions = 0;
                    int c = 1;
                    while (c < arrow)
                    {
                        string name;
                        if (w[c] == "not")
                        {
                            if (c + 1 >= arrow) return Fail("not takes a value name", lineNumber);
                            name = w[c + 1];
                            c += 2;
                        }
                        else if (c + 2 < arrow && Operators.Contains(w[c + 1]))
                        {
                            name = w[c];
                            if (!IsNumber(w[c + 2])) return Fail("not a number: " + w[c + 2], lineNumber);
                            c += 3;
                        }
                        else
                        {
                            name = w[c];
                            c += 1;
                        }

                        conditions++;
                        if (!IsBuiltin(name) && seenValues.Add(name)) values.Add(name);

                        if (c < arrow)
                        {
                            if (w[c] != "and") return Fail("conditions are joined with `and`, not " + w[c], lineNumber);
                            ++c;
                            if (c >= arrow) return Fail("`and` needs a condition after it", lineNumber);
                        }
                    }
                    if (conditions == 0) return Fail("a rule needs a condition", lineNumber);
                    pending.Add((w[arrow + 1], lineNumber));
                    break;
                }

                default:
                    return Fail("unknown entry " + w[0] + " (texture, frame, clip, when)", lineNumber);
            }
        }

        if (clips.Count == 0) return Fail("there must be at least one clip", 0);
        foreach ((string clip, int line) in pending)
        {
            if (!clips.Contains(clip)) return Fail("no clip named " + clip, line);
        }

        return new AnimationFile(new EquatableArray<string>(clips.ToArray()), new EquatableArray<string>(values.ToArray()), texture, textureLine, null, 0);
    }

    // std::from_chars of an int: an optional '-' and digits, nothing else
    private static bool IsInteger(string text)
    {
        int start = text.Length > 0 && text[0] == '-' ? 1 : 0;
        if (start == text.Length) return false;
        for (int i = start; i < text.Length; i++)
        {
            if (text[i] < '0' || text[i] > '9') return false;
        }
        return int.TryParse(text, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out _);
    }

    // std::from_chars of a double (general format): no leading '+', no surrounding space
    private static bool IsNumber(string text) =>
        text.Length > 0 && text[0] != '+' && !char.IsWhiteSpace(text[0]) && !char.IsWhiteSpace(text[text.Length - 1])
        && double.TryParse(text, NumberStyles.AllowLeadingSign | NumberStyles.AllowDecimalPoint | NumberStyles.AllowExponent,
            CultureInfo.InvariantCulture, out _);
}

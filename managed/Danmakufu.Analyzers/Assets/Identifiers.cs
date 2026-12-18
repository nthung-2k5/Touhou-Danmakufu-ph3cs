using System.Collections.Generic;
using System.Globalization;
using System.Text;

namespace Danmakufu.Analyzers.Assets;

/// <summary>Turns file, folder, clip and graphic names into C# identifiers.</summary>
internal static class Identifiers
{
    /// <summary>
    /// <paramref name="name"/> as an identifier: every character an identifier cannot hold becomes '_' (runs of them one '_'),
    /// the first letter is upper-cased, and a name that starts with a digit gets a leading '_'.
    /// "Title.png" -> "Title_png", "default_system" -> "Default_system", "boss (1).png" -> "Boss_1_png", "3way" -> "_3way".
    /// </summary>
    public static string From(string name)
    {
        var sb = new StringBuilder(name.Length + 1);
        bool lastWasUnderscore = false;
        foreach (char c in name)
        {
            if (IsPart(c) && c != '_')
            {
                sb.Append(c);
                lastWasUnderscore = false;
            }
            else if (!lastWasUnderscore)
            {
                sb.Append('_');
                lastWasUnderscore = true;
            }
        }

        // Underscores at the ends only come from characters that were dropped, or from the name itself: keep a name's own leading
        // underscores ("_hidden"), drop the trailing ones that a dropped character left ("boss)" -> "boss")
        string text = sb.ToString();
        if (!name.EndsWith("_", System.StringComparison.Ordinal)) text = text.TrimEnd('_');
        if (!name.StartsWith("_", System.StringComparison.Ordinal)) text = text.TrimStart('_');
        if (text.Length == 0) return "_";

        // (an upper-case first letter also keeps it clear of every C# keyword, which are all lower case)
        if (char.IsLetter(text[0])) text = char.ToUpperInvariant(text[0]) + text.Substring(1);
        else if (text[0] != '_') text = "_" + text;
        return text;
    }

    private static bool IsPart(char c) => CharUnicodeInfo.GetUnicodeCategory(c) switch
    {
        UnicodeCategory.UppercaseLetter or UnicodeCategory.LowercaseLetter or UnicodeCategory.TitlecaseLetter
            or UnicodeCategory.ModifierLetter or UnicodeCategory.OtherLetter or UnicodeCategory.LetterNumber
            or UnicodeCategory.DecimalDigitNumber or UnicodeCategory.ConnectorPunctuation
            or UnicodeCategory.NonSpacingMark or UnicodeCategory.SpacingCombiningMark => true,
        _ => false,
    };
}

/// <summary>
/// The names already used in one class. A second name that comes out the same gets "_2", "_3" ...; a name the same as the class
/// gets a trailing '_' (a member cannot be called like the type it is in, CS0542).
/// </summary>
internal sealed class NameScope(string typeName)
{
    private readonly HashSet<string> _used = new(System.StringComparer.Ordinal);

    /// <summary>A unique identifier for <paramref name="wanted"/>, and whether it had to be changed.</summary>
    public string Claim(string wanted, out bool renamed)
    {
        string name = wanted == typeName ? wanted + "_" : wanted;
        renamed = false;
        if (_used.Add(name)) return name;

        renamed = true;
        for (int i = 2; ; i++)
        {
            string candidate = name + "_" + i.ToString(CultureInfo.InvariantCulture);
            if (_used.Add(candidate)) return candidate;
        }
    }
}

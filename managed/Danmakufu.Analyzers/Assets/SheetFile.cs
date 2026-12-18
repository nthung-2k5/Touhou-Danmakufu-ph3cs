using System.Collections.Generic;
using System.Globalization;
using System.Text;

namespace Danmakufu.Analyzers.Assets;

/// <summary>One graphic of a sheet that has a name: <c>ShotData { id = 3 name = Needle ... }</c>.</summary>
internal readonly record struct SheetEntry(string Name, int Id, int Line);

/// <summary>
/// A shot or item sheet (<c>ShotData { ... }</c> / <c>ItemData { ... }</c> blocks, as LoadEnemyShotData, LoadPlayerShotData and
/// LoadItemData read them). The engine skips keys it does not know, so a block may carry a <c>name</c> (a word or a string): each
/// named graphic becomes a constant holding its id.
/// </summary>
internal sealed record SheetFile(bool IsSheet, EquatableArray<SheetEntry> Entries)
{
    public static readonly SheetFile NotASheet = new(false, EquatableArray<SheetEntry>.Empty);

    private enum Kind { Word, Number, Text, Symbol }

    private readonly record struct Token(Kind Kind, string Text, int Line);

    public static SheetFile Parse(string text)
    {
        List<Token> tokens = Tokenize(text);
        var entries = new List<SheetEntry>();
        bool isSheet = false;

        for (int i = 0; i < tokens.Count; i++)
        {
            if (tokens[i].Kind != Kind.Word || tokens[i].Text is not ("ShotData" or "ItemData")) continue;
            if (i + 1 >= tokens.Count || tokens[i + 1].Text != "{") continue;
            isSheet = true;

            int depth = 0;
            int? id = null;
            string? name = null;
            int nameLine = 0;
            int j = i + 1;
            for (; j < tokens.Count; j++)
            {
                Token t = tokens[j];
                if (t.Kind == Kind.Symbol && t.Text == "{") depth++;
                else if (t.Kind == Kind.Symbol && t.Text == "}")
                {
                    if (--depth == 0) break;
                }
                else if (depth == 1 && t.Kind == Kind.Word && j + 2 < tokens.Count && tokens[j + 1].Text == "=")
                {
                    Token value = tokens[j + 2];
                    if (t.Text == "id" && value.Kind == Kind.Number
                        && int.TryParse(value.Text, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out int parsed))
                    {
                        id = parsed;
                    }
                    else if (t.Text == "name" && value.Kind is Kind.Word or Kind.Text && value.Text.Length > 0)
                    {
                        name = value.Text;
                        nameLine = value.Line;
                    }
                }
            }

            if (id is >= 0 && name is not null) entries.Add(new SheetEntry(name, id.Value, nameLine));
            i = j;
        }

        return isSheet ? new SheetFile(true, new EquatableArray<SheetEntry>(entries.ToArray())) : NotASheet;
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

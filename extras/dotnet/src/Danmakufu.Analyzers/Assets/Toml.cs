using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text;
using System.Text.RegularExpressions;

namespace Danmakufu.Analyzers.Assets;

/// <summary>A value of a TOML file, with the line it starts at.</summary>
internal abstract class TomlNode(int line)
{
    public int Line { get; } = line;
}

internal sealed class TomlTable(int line) : TomlNode(line)
{
    private readonly Dictionary<string, TomlEntry> _entries = new(StringComparer.Ordinal);

    /// <summary>The entries as they are written.</summary>
    public List<TomlEntry> Entries { get; } = [];

    /// <summary>Written out in full ([a.b] or { }), so it cannot be written again.</summary>
    public bool Defined { get; set; }

    /// <summary>Written { }: nothing can be added to it.</summary>
    public bool Inline { get; set; }

    public TomlNode? this[string key] => _entries.TryGetValue(key, out TomlEntry entry) ? entry.Value : null;

    public void Add(string key, TomlNode value, int line)
    {
        var entry = new TomlEntry(key, value, line);
        _entries.Add(key, entry);
        Entries.Add(entry);
    }
}

internal readonly record struct TomlEntry(string Key, TomlNode Value, int Line);

internal sealed class TomlArray(int line) : TomlNode(line)
{
    public List<TomlNode> Items { get; } = [];

    /// <summary>Made of [[tables]].</summary>
    public bool OfTables { get; set; }
}

internal sealed class TomlString(int line, string value) : TomlNode(line)
{
    public string Value { get; } = value;
}

internal sealed class TomlNumber(int line, double value, bool isWhole) : TomlNode(line)
{
    public double Value { get; } = value;

    /// <summary>Written without a point or an exponent.</summary>
    public bool IsWhole { get; } = isWhole;
}

internal sealed class TomlBool(int line, bool value) : TomlNode(line)
{
    public bool Value { get; } = value;
}

/// <summary>A date or a time: read, but nothing here uses one.</summary>
internal sealed class TomlDate(int line) : TomlNode(line);

/// <summary>What is wrong with a TOML file, and where.</summary>
internal readonly record struct TomlError(int Line, string Message);

/// <summary>
/// A reader of TOML 1.0, for the sheets the generator reads (the engine reads them with toml++). It is written here because a library
/// would have to be shipped and loaded beside the analyzer in every compiler and editor. The tests in tests/sheets hold the two to
/// the same answers.
/// </summary>
internal sealed class TomlReader
{
    private sealed class SyntaxException(int line, string message) : Exception(message)
    {
        public int Line { get; } = line;
    }

    private static readonly Regex Whole = new(@"^(?:[+-]?(?:0|[1-9](?:_?[0-9])*)|0x[0-9A-Fa-f](?:_?[0-9A-Fa-f])*|0o[0-7](?:_?[0-7])*|0b[01](?:_?[01])*)$");
    private static readonly Regex Real = new(@"^[+-]?(?:0|[1-9](?:_?[0-9])*)(?:\.[0-9](?:_?[0-9])*)?(?:[eE][+-]?[0-9](?:_?[0-9])*)?$");
    private static readonly Regex Date = new(@"^(?:\d{4}-\d\d-\d\d(?:[Tt ]\d\d:\d\d:\d\d(?:\.\d+)?(?:[Zz]|[+-]\d\d:\d\d)?)?|\d\d:\d\d:\d\d(?:\.\d+)?)$");

    private readonly string _text;
    private int _at;
    private int _line = 1;

    private TomlReader(string text) => _text = text.Replace("\r\n", "\n");

    /// <summary>The file's tables. With an error, what was read before it.</summary>
    public static TomlTable Read(string text, out TomlError? error)
    {
        var reader = new TomlReader(text);
        var root = new TomlTable(1);
        error = null;
        try
        {
            reader.ReadFile(root);
        }
        catch (SyntaxException e)
        {
            error = new TomlError(e.Line, e.Message);
        }
        return root;
    }

    private char Current => _at < _text.Length ? _text[_at] : '\0';
    private bool AtEnd => _at >= _text.Length;

    private bool Starts(string what) => string.CompareOrdinal(_text, _at, what, 0, what.Length) == 0;

    private SyntaxException Wrong(string message) => new(_line, message);

    private void Expect(char c, string where)
    {
        if (Current != c || AtEnd) throw Wrong($"a {c} is missing {where}");
        _at++;
    }

    private void SkipSpaces()
    {
        while (Current is ' ' or '\t') _at++;
    }

    private void SkipComment()
    {
        if (Current != '#') return;
        while (!AtEnd && Current != '\n') _at++;
    }

    // Spaces, comments and line ends
    private void SkipLines()
    {
        while (true)
        {
            SkipSpaces();
            SkipComment();
            if (AtEnd || Current != '\n') return;
            _at++;
            _line++;
        }
    }

    private void EndLine(string after)
    {
        SkipSpaces();
        SkipComment();
        if (!AtEnd && Current != '\n') throw Wrong($"only a comment can follow {after} on its line");
    }

    private void ReadFile(TomlTable root)
    {
        if (Current == '\uFEFF') _at++;
        TomlTable table = root;
        while (true)
        {
            SkipLines();
            if (AtEnd) return;
            if (Current == '[') table = ReadHeader(root);
            else
            {
                ReadPair(table);
                EndLine("a value");
            }
        }
    }

    // [a.b] or [[a.b]]
    private TomlTable ReadHeader(TomlTable root)
    {
        int line = _line;
        bool ofTables = Starts("[[");
        _at += ofTables ? 2 : 1;
        List<string> path = ReadPath();
        Expect(']', "after the table's name");
        if (ofTables) Expect(']', "after the table's name");
        EndLine("a table's name");

        TomlTable parent = root;
        for (int i = 0; i < path.Count - 1; i++) parent = Into(parent, path[i], line);

        string name = path[path.Count - 1];
        TomlNode? there = parent[name];
        var table = new TomlTable(line) { Defined = true };
        if (ofTables)
        {
            if (there is null) parent.Add(name, there = new TomlArray(line) { OfTables = true }, line);
            if (there is not TomlArray { OfTables: true } array) throw new SyntaxException(line, $"{name} is there already");
            array.Items.Add(table);
            return table;
        }
        if (there is TomlTable { Defined: false, Inline: false } implied)
        {
            implied.Defined = true;
            return implied;
        }
        if (there is not null) throw new SyntaxException(line, $"[{string.Join(".", path)}] is written twice");
        parent.Add(name, table, line);
        return table;
    }

    private static TomlTable Into(TomlTable table, string key, int line)
    {
        switch (table[key])
        {
            case null:
                var made = new TomlTable(line);
                table.Add(key, made, line);
                return made;
            case TomlTable { Inline: false } sub:
                return sub;
            case TomlArray { OfTables: true } array:
                return (TomlTable)array.Items[array.Items.Count - 1];
            default:
                throw new SyntaxException(line, $"{key} is a value, not a table");
        }
    }

    private List<string> ReadPath()
    {
        var path = new List<string>();
        while (true)
        {
            SkipSpaces();
            path.Add(ReadKey());
            SkipSpaces();
            if (Current != '.') return path;
            _at++;
        }
    }

    private string ReadKey()
    {
        if (Current == '"' && !Starts("\"\"\"")) return ReadBasic();
        if (Current == '\'' && !Starts("'''")) return ReadLiteral();
        int start = _at;
        while (Current is >= 'a' and <= 'z' or >= 'A' and <= 'Z' or >= '0' and <= '9' or '_' or '-') _at++;
        if (_at == start) throw Wrong(char.IsLetter(Current) ? "a name with letters beyond a to z is written in quotes" : "a name is missing");
        return _text.Substring(start, _at - start);
    }

    private void ReadPair(TomlTable table)
    {
        int line = _line;
        List<string> path = ReadPath();
        Expect('=', $"after {string.Join(".", path)}");
        for (int i = 0; i < path.Count - 1; i++)
        {
            bool isNew = table[path[i]] is null;
            table = Into(table, path[i], line);
            if (isNew) table.Defined = true;
        }
        string key = path[path.Count - 1];
        if (table[key] is not null) throw Wrong($"{key} is given twice");
        SkipSpaces();
        table.Add(key, ReadValue(), line);
    }

    private TomlNode ReadValue()
    {
        int line = _line;
        switch (Current)
        {
            case '"':
                return new TomlString(line, Starts("\"\"\"") ? ReadLong('"') : ReadBasic());
            case '\'':
                return new TomlString(line, Starts("'''") ? ReadLong('\'') : ReadLiteral());
            case '[':
                return ReadArray();
            case '{':
                return ReadInline();
        }

        int start = _at;
        while (!AtEnd && Current is not (',' or ']' or '}' or '#' or '\n' or ' ' or '\t')) _at++;
        // (a date and its time may have a space between them)
        if (_at - start == 10 && Current == ' ' && _at + 1 < _text.Length && char.IsDigit(_text[_at + 1]) && Date.IsMatch(_text.Substring(start, 10)))
        {
            _at++;
            while (!AtEnd && Current is not (',' or ']' or '}' or '#' or '\n' or ' ' or '\t')) _at++;
        }
        string word = _text.Substring(start, _at - start);
        switch (word)
        {
            case "":
                throw Wrong("a value is missing");
            case "true":
            case "false":
                return new TomlBool(line, word == "true");
            case "inf" or "+inf":
                return new TomlNumber(line, double.PositiveInfinity, false);
            case "-inf":
                return new TomlNumber(line, double.NegativeInfinity, false);
            case "nan" or "+nan" or "-nan":
                return new TomlNumber(line, double.NaN, false);
        }
        string digits = word.Replace("_", "");
        if (Whole.IsMatch(word))
        {
            int radix = digits.StartsWith("0x", StringComparison.Ordinal) ? 16 : digits.StartsWith("0o", StringComparison.Ordinal) ? 8
                : digits.StartsWith("0b", StringComparison.Ordinal) ? 2 : 10;
            try
            {
                long value = radix == 10 ? long.Parse(digits, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture)
                    : Convert.ToInt64(digits.Substring(2), radix);
                return new TomlNumber(line, value, true);
            }
            catch (OverflowException)
            {
                throw Wrong($"{word} is too large");
            }
        }
        if (Real.IsMatch(word) && double.TryParse(digits, NumberStyles.Float, CultureInfo.InvariantCulture, out double real))
        {
            return new TomlNumber(line, real, false);
        }
        if (Date.IsMatch(word)) return new TomlDate(line);
        throw Wrong($"{word} is no value (words are written in quotes)");
    }

    private TomlArray ReadArray()
    {
        var array = new TomlArray(_line);
        _at++;
        while (true)
        {
            SkipLines();
            if (Current == ']') break;
            if (AtEnd) throw new SyntaxException(array.Line, "a ] is missing at the end of the list that starts here");
            array.Items.Add(ReadValue());
            SkipLines();
            if (Current == ',') _at++;
            else if (!AtEnd && Current != ']') throw Wrong("a , or ] is missing in a list");
        }
        _at++;
        return array;
    }

    private TomlTable ReadInline()
    {
        var table = new TomlTable(_line);
        _at++;
        SkipSpaces();
        if (Current != '}')
        {
            while (true)
            {
                SkipSpaces();
                if (Current == '\n') throw Wrong("a table in { } has to stay on one line");
                ReadPair(table);
                SkipSpaces();
                if (Current != ',') break;
                _at++;
            }
        }
        if (Current == '\n') throw Wrong("a table in { } has to stay on one line");
        Expect('}', "at the end of a table");
        table.Defined = table.Inline = true;
        return table;
    }

    private string ReadLiteral()
    {
        int start = ++_at;
        while (!AtEnd && Current is not ('\'' or '\n')) _at++;
        if (Current != '\'') throw Wrong("a ' is missing at the end of a text");
        return _text.Substring(start, _at++ - start);
    }

    private string ReadBasic()
    {
        var sb = new StringBuilder();
        _at++;
        while (Current != '"')
        {
            if (AtEnd || Current == '\n') throw Wrong("a \" is missing at the end of a text");
            if (Current == '\\') ReadEscape(sb);
            else sb.Append(_text[_at++]);
        }
        _at++;
        return sb.ToString();
    }

    // """text""" or '''text''', over several lines
    private string ReadLong(char quote)
    {
        var end = new string(quote, 3);
        var sb = new StringBuilder();
        _at += 3;
        if (Current == '\n')
        {
            _at++;
            _line++;
        }
        while (!Starts(end))
        {
            if (AtEnd) throw Wrong($"{end} is missing at the end of a text");
            if (Current == '\\' && quote == '"')
            {
                int next = _at + 1;
                while (next < _text.Length && _text[next] is ' ' or '\t') next++;
                if (next < _text.Length && _text[next] == '\n') // a \ at the end of a line joins it to the next text
                {
                    _at = next;
                    while (Current is ' ' or '\t' or '\n')
                    {
                        if (Current == '\n') _line++;
                        _at++;
                    }
                }
                else ReadEscape(sb);
                continue;
            }
            if (Current == '\n') _line++;
            sb.Append(_text[_at++]);
        }
        _at += 3;
        for (int i = 0; i < 2 && Current == quote; i++, _at++) sb.Append(quote); // a text may end with one or two quotes of its own
        return sb.ToString();
    }

    private void ReadEscape(StringBuilder sb)
    {
        _at++;
        char c = Current;
        _at++;
        int digits = 0;
        switch (c)
        {
            case 'b': sb.Append('\b'); break;
            case 't': sb.Append('\t'); break;
            case 'n': sb.Append('\n'); break;
            case 'f': sb.Append('\f'); break;
            case 'r': sb.Append('\r'); break;
            case '"' or '\\': sb.Append(c); break;
            case 'u': digits = 4; break;
            case 'U': digits = 8; break;
            default: throw Wrong("a \\ in a text is written \\\\ (or use '...')");
        }
        if (digits == 0) return;
        if (_at + digits > _text.Length
            || !int.TryParse(_text.Substring(_at, digits), NumberStyles.AllowHexSpecifier, CultureInfo.InvariantCulture, out int code)
            || code is < 0 or > 0x10FFFF or >= 0xD800 and <= 0xDFFF) throw Wrong($"\\{c} needs the {digits} digits of a character");
        sb.Append(char.ConvertFromUtf32(code));
        _at += digits;
    }
}

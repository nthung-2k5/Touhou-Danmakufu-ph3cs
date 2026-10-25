namespace Danmakufu.Host;

/// <summary>
/// Named values that outlive a script - the old <c>SetCommonData</c> / <c>GetAreaCommonData</c> family. Values live in areas
/// (<c>"default"</c> unless named) and are a number, a bool, a string or an array of those; every script in the process sees
/// the same data, so a package script can hand things to its stages. An area can be saved to and loaded from a file.
/// </summary>
/// <remarks>
/// The file is this engine's own (a "DNHC" header, a version and tagged values), not the original's: saved data of the
/// classic engine was never compatible with it.
/// </remarks>
public static class CommonData
{
    public const string DefaultArea = "default";

    private const uint Magic = 0x43484E44; // "DNHC" little-endian
    private const int Version = 1;

    private enum Tag : byte { Number, Bool, Text, Array }

    private static readonly Dictionary<string, Dictionary<string, object>> Areas = new(StringComparer.Ordinal);

    /// <summary>Sets <paramref name="key"/> to a number, bool, string or an array (<c>object[]</c>) of those.</summary>
    public static void Set(string key, object value, string area = DefaultArea)
    {
        Validate(value);
        if (!Areas.TryGetValue(area, out var values)) Areas[area] = values = new(StringComparer.Ordinal);
        values[key] = Normalize(value);
    }

    /// <summary>The value of <paramref name="key"/> as a <typeparamref name="T"/>, or <paramref name="fallback"/> if it is missing or of another type.</summary>
    public static T Get<T>(string key, T fallback, string area = DefaultArea)
    {
        if (Areas.TryGetValue(area, out var values) && values.TryGetValue(key, out object? value))
        {
            if (value is T typed) return typed;
            if (value is double number && typeof(T) == typeof(int)) return (T)(object)(int)number;
            if (value is double asFloat && typeof(T) == typeof(float)) return (T)(object)(float)asFloat;
            if (value is double asLong && typeof(T) == typeof(long)) return (T)(object)(long)asLong;
        }
        return fallback;
    }

    public static bool Contains(string key, string area = DefaultArea) =>
        Areas.TryGetValue(area, out var values) && values.ContainsKey(key);

    public static bool Remove(string key, string area = DefaultArea) =>
        Areas.TryGetValue(area, out var values) && values.Remove(key);

    public static bool ContainsArea(string area) => Areas.ContainsKey(area);

    /// <summary>Every key of <paramref name="area"/> (empty when there is no such area).</summary>
    public static IReadOnlyCollection<string> Keys(string area = DefaultArea) =>
        Areas.TryGetValue(area, out var values) ? [.. values.Keys] : [];

    public static IReadOnlyCollection<string> AreaNames => [.. Areas.Keys];

    public static void ClearArea(string area) => Areas.Remove(area);

    public static void ClearAll() => Areas.Clear();

    /// <summary>Writes <paramref name="area"/> to <paramref name="path"/> (creating the folder).</summary>
    public static void Save(string path, string area = DefaultArea)
    {
        if (Path.GetDirectoryName(Path.GetFullPath(path)) is { Length: > 0 } directory) Directory.CreateDirectory(directory);

        using var writer = new BinaryWriter(File.Create(path));
        writer.Write(Magic);
        writer.Write(Version);

        var values = Areas.TryGetValue(area, out var found) ? found : [];
        writer.Write(values.Count);
        foreach (var (key, value) in values.OrderBy(pair => pair.Key, StringComparer.Ordinal)) // stable files
        {
            writer.Write(key);
            WriteValue(writer, value);
        }
    }

    /// <summary>Replaces <paramref name="area"/> with the contents of <paramref name="path"/>; false (and the area untouched) if the file is missing or not valid.</summary>
    public static bool Load(string path, string area = DefaultArea)
    {
        try
        {
            using var reader = new BinaryReader(File.OpenRead(path));
            if (reader.ReadUInt32() != Magic || reader.ReadInt32() != Version) return false;

            int count = reader.ReadInt32();
            var loaded = new Dictionary<string, object>(StringComparer.Ordinal);
            for (int i = 0; i < count; i++) loaded[reader.ReadString()] = ReadValue(reader);

            Areas[area] = loaded;
            return true;
        }
        catch (Exception ex) when (ex is IOException or EndOfStreamException or InvalidDataException or UnauthorizedAccessException)
        {
            return false;
        }
    }

    // Numbers are stored as double whatever the caller passed in, like the old engine's single number type
    private static object Normalize(object value) => value switch
    {
        double or bool or string => value,
        object[] items => Array.ConvertAll(items, Normalize),
        _ => Convert.ToDouble(value, System.Globalization.CultureInfo.InvariantCulture),
    };

    private static void Validate(object? value)
    {
        switch (value)
        {
            case null:
                throw new ArgumentNullException(nameof(value));
            case bool or string:
                return;
            case object[] items:
                foreach (object? item in items) Validate(item);
                return;
            case sbyte or byte or short or ushort or int or uint or long or ulong or float or double:
                return;
            default:
                throw new ArgumentException($"CommonData holds numbers, bools, strings and arrays of those, not {value.GetType().Name}.", nameof(value));
        }
    }

    private static void WriteValue(BinaryWriter writer, object value)
    {
        switch (value)
        {
            case double number:
                writer.Write((byte)Tag.Number);
                writer.Write(number);
                break;
            case bool flag:
                writer.Write((byte)Tag.Bool);
                writer.Write(flag);
                break;
            case string text:
                writer.Write((byte)Tag.Text);
                writer.Write(text);
                break;
            case object[] items:
                writer.Write((byte)Tag.Array);
                writer.Write(items.Length);
                foreach (object item in items) WriteValue(writer, item);
                break;
        }
    }

    private static object ReadValue(BinaryReader reader, int depth = 0)
    {
        if (depth > 32) throw new InvalidDataException("nested too deeply");

        switch ((Tag)reader.ReadByte())
        {
            case Tag.Number: return reader.ReadDouble();
            case Tag.Bool: return reader.ReadBoolean();
            case Tag.Text: return reader.ReadString();
            case Tag.Array:
                int length = reader.ReadInt32();
                if (length < 0 || length > reader.BaseStream.Length - reader.BaseStream.Position)
                    throw new InvalidDataException("array longer than the file");

                var items = new object[length];
                for (int i = 0; i < length; i++) items[i] = ReadValue(reader, depth + 1);
                return items;
            default:
                throw new InvalidDataException("unknown value tag");
        }
    }
}

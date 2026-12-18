namespace Danmakufu.Host;

/// <summary>
/// Named values that outlive a script - the old <c>SetCommonData</c> / <c>SetAreaCommonData</c> family. Values live in areas and are
/// a number, a bool, a string or an array of those; every script in the process sees the same data, so a package script can hand
/// things to its stages. An area can be saved to and loaded from a file.
/// <para>
/// A named area is reached through the indexer of <see cref="Areas"/>: <c>CommonData.Areas["Score"].Set("High_Score", 100)</c>
/// (the old <c>SetAreaCommonData("Score", "High_Score", 100)</c>). The default area, which the old <c>SetCommonData(key, value)</c> family
/// used, has its own functions without it: <c>CommonData.SetDefault("High_Score", 100)</c>.
/// </para>
/// </summary>
/// <remarks>
/// The file is this engine's own (a "DNHC" header, a version and tagged values), not the original's: saved data of the
/// classic engine was never compatible with it.
/// </remarks>
public static class CommonData
{
    /// <summary>The name of the area the <c>...Default</c> functions work on.</summary>
    public const string DefaultArea = "default";

    internal const uint Magic = 0x43484E44; // "DNHC" little-endian
    internal const int Version = 1;

    internal enum Tag : byte { Number, Bool, Text, Array }

    internal static readonly Dictionary<string, Dictionary<string, object>> Store = new(StringComparer.Ordinal);

    /// <summary>The named areas: <c>CommonData.Areas["Score"]</c> is the area called Score (it need not exist yet; the first <c>Set</c> makes it).</summary>
    public static CommonDataAreas Areas => default;

    /// <summary>
    /// What <see cref="DefaultPath"/> calls the game: <c>data/{SaveName}_common_{area}.dat</c>. Set it once to your own name. (The classic
    /// engine named the file after the main script; there is no single main script here, so it is a name you choose.)
    /// </summary>
    public static string SaveName { get; set; } = "game";

    /// <summary>The file SaveCommonDataAreaA1 / LoadCommonDataAreaA1 use for <paramref name="area"/>: <c>data/{SaveName}_common_{area}.dat</c>, relative to the engine folder.</summary>
    public static string DefaultPath(string area) => $"data/{SaveName}_common_{area}.dat";

    /// <summary>Forgets every area, the default one included.</summary>
    public static void ClearAll() => Store.Clear();

    // ---- The default area: the old SetCommonData(key, value) family, which has no area argument ----

    /// <summary>SetCommonData: sets <paramref name="key"/> of the default area to a number, bool, string, or an array or list of those (see <see cref="CommonDataArea.Set"/>).</summary>
    public static void SetDefault(string key, object value) => Areas[DefaultArea].Set(key, value);

    /// <summary>GetCommonData: the value of <paramref name="key"/> as a <typeparamref name="T"/>, or <paramref name="fallback"/> if it is missing or of another type (see <see cref="CommonDataArea.Get{T}"/>).</summary>
    public static T GetDefault<T>(string key, T fallback) => Areas[DefaultArea].Get(key, fallback);

    /// <summary>IsExistCommonData.</summary>
    public static bool ContainsDefault(string key) => Areas[DefaultArea].Contains(key);

    /// <summary>DeleteCommonData: removes <paramref name="key"/>; false if it was not there.</summary>
    public static bool RemoveDefault(string key) => Areas[DefaultArea].Remove(key);

    /// <summary>GetCommonDataKeyList.</summary>
    public static IReadOnlyCollection<string> DefaultKeys() => Areas[DefaultArea].Keys;

    /// <summary>ClearCommonData: forgets everything in the default area.</summary>
    public static void ClearDefault() => Areas[DefaultArea].Clear();

    // How deep arrays may nest: what a file may hold (ReadValue), so that whatever is set can be saved and read back
    internal const int MaxDepth = 32;

    // Numbers are stored as double whatever the caller passed in, like the old engine's single number type; every array or list is
    // stored as a fresh object[], so a caller's array changed later does not change the data
    internal static object Normalize(object value) => value switch
    {
        double or bool or string => value,
        System.Collections.IList items => NormalizeList(items),
        _ => Convert.ToDouble(value, System.Globalization.CultureInfo.InvariantCulture),
    };

    private static object[] NormalizeList(System.Collections.IList items)
    {
        var result = new object[items.Count];
        for (int i = 0; i < result.Length; i++) result[i] = Normalize(items[i]!);
        return result;
    }

    internal static void Validate(object? value) => Validate(value, 0);

    private static void Validate(object? value, int depth)
    {
        switch (value)
        {
            case null:
                throw new ArgumentNullException(nameof(value), "CommonData holds no null, also not inside an array.");
            case bool or string:
                return;
            case sbyte or byte or short or ushort or int or uint or long or ulong or float or double:
                return;
            // arrays of any of these (int[], string[], object[], double[][] ...) and lists (List<T>, ImmutableArray<T> ...)
            case System.Collections.IList items when value is not System.Collections.IDictionary:
                if (depth >= MaxDepth) throw new ArgumentException($"CommonData arrays nest at most {MaxDepth} deep.", nameof(value));
                foreach (object? item in items) Validate(item, depth + 1);
                return;
            default:
                throw new ArgumentException($"CommonData holds numbers, bools, strings and arrays or lists of those, not {value.GetType().Name}.", nameof(value));
        }
    }

    // An area's values as bytes: what its file holds, and what a replay keeps of it
    internal static byte[] Encode(IReadOnlyDictionary<string, object>? values)
    {
        using var bytes = new MemoryStream();
        using (var writer = new BinaryWriter(bytes, System.Text.Encoding.UTF8, leaveOpen: true))
        {
            writer.Write(Magic);
            writer.Write(Version);
            writer.Write(values?.Count ?? 0);
            if (values is not null)
            {
                foreach (var (key, value) in values.OrderBy(pair => pair.Key, StringComparer.Ordinal)) // stable bytes
                {
                    writer.Write(key);
                    WriteValue(writer, value);
                }
            }
        }
        return bytes.ToArray();
    }

    // The values Encode wrote, or null if the bytes are not an area
    internal static Dictionary<string, object>? Decode(byte[] bytes)
    {
        try
        {
            using var reader = new BinaryReader(new MemoryStream(bytes, writable: false));
            if (reader.ReadUInt32() != Magic || reader.ReadInt32() != Version) return null;

            int count = reader.ReadInt32();
            if (count < 0 || count > bytes.Length) return null;
            var values = new Dictionary<string, object>(StringComparer.Ordinal);
            for (int i = 0; i < count; i++) values[reader.ReadString()] = ReadValue(reader);
            return values;
        }
        catch (Exception ex) when (ex is EndOfStreamException or InvalidDataException or IOException)
        {
            return null;
        }
    }

    // GetAreaCommonData and its kin: the value of key as a T, or fallback if it is missing or of another type
    internal static T Get<T>(IReadOnlyDictionary<string, object>? values, string key, T fallback) =>
        values is not null && values.TryGetValue(key, out object? value) && TryConvert(value, typeof(T), out object? converted)
            ? (T)converted!
            : fallback;

    /// <summary>
    /// A stored value as a <paramref name="type"/>: a number as any numeric type (cut toward zero for the whole-number ones), and an
    /// array as an array (<c>int[]</c>, <c>string[][]</c> ...), a <c>List&lt;T&gt;</c> or one of the list interfaces, each item
    /// converted the same way. Arrays always come out as copies. False if the value, or any item of it, is not of that type.
    /// </summary>
    internal static bool TryConvert(object value, Type type, out object? result)
    {
        result = null;
        if (value is object[] items)
        {
            if (type == typeof(object) || type == typeof(object[])) return TryConvertItems(items, typeof(object), out result);
            if (type.IsArray && type.GetArrayRank() == 1) return TryConvertItems(items, type.GetElementType()!, out result);
            if (ListElement(type, out Type? element, out bool needsList))
            {
                if (!TryConvertItems(items, element!, out object? array)) return false;
                result = needsList ? Activator.CreateInstance(typeof(List<>).MakeGenericType(element!), array) : array;
                return true;
            }
            return false;
        }

        Type target = Nullable.GetUnderlyingType(type) ?? type;
        if (value is double number && target != typeof(double) && target != typeof(object))
        {
            result = target switch
            {
                _ when target == typeof(int) => (int)number,
                _ when target == typeof(long) => (long)number,
                _ when target == typeof(float) => (float)number,
                _ when target == typeof(short) => (short)number,
                _ when target == typeof(byte) => (byte)number,
                _ when target == typeof(sbyte) => (sbyte)number,
                _ when target == typeof(ushort) => (ushort)number,
                _ when target == typeof(uint) => (uint)number,
                _ when target == typeof(ulong) => (ulong)number,
                _ when target == typeof(decimal) => (decimal)number,
                _ => null,
            };
            return result is not null;
        }

        if (!type.IsInstanceOfType(value)) return false;
        result = value;
        return true;
    }

    private static bool TryConvertItems(object[] items, Type element, out object? result)
    {
        Array array = Array.CreateInstance(element, items.Length);
        for (int i = 0; i < items.Length; i++)
        {
            if (!TryConvert(items[i], element, out object? item))
            {
                result = null;
                return false;
            }
            array.SetValue(item, i);
        }
        result = array;
        return true;
    }

    // List<T> and the interfaces of a list: an array serves the read-only ones, the ones that can grow get a List<T>
    private static bool ListElement(Type type, out Type? element, out bool needsList)
    {
        element = null;
        needsList = false;
        if (!type.IsGenericType) return false;
        Type definition = type.GetGenericTypeDefinition();
        if (definition == typeof(List<>) || definition == typeof(IList<>) || definition == typeof(ICollection<>))
        {
            needsList = true;
        }
        else if (definition != typeof(IReadOnlyList<>) && definition != typeof(IReadOnlyCollection<>) && definition != typeof(IEnumerable<>))
        {
            return false;
        }
        element = type.GetGenericArguments()[0];
        return true;
    }

    internal static void WriteValue(BinaryWriter writer, object value)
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

    internal static object ReadValue(BinaryReader reader, int depth = 0)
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

/// <summary>The named areas of <see cref="CommonData"/>, indexed by name: <c>CommonData.Areas["Score"]</c>.</summary>
public readonly struct CommonDataAreas
{
    /// <summary>The area called <paramref name="name"/>; it need not exist yet.</summary>
    public CommonDataArea this[string name] => new(name);

    /// <summary>IsCommonDataAreaExists: whether an area of that name holds anything (an area exists from its first <c>Set</c> or a successful <c>Load</c>).</summary>
    public bool Contains(string name) => CommonData.Store.ContainsKey(name);

    /// <summary>GetCommonDataAreaKeyList: the names of the areas that exist.</summary>
    public IReadOnlyCollection<string> Names => [.. CommonData.Store.Keys];
}

/// <summary>
/// One area of <see cref="CommonData"/>, from <c>CommonData.Areas["name"]</c>. It is only the area's name: it stays valid whatever
/// happens to the area, and sees changes made through any other copy.
/// </summary>
public readonly struct CommonDataArea
{
    internal CommonDataArea(string name) => Name = name ?? throw new ArgumentNullException(nameof(name));

    /// <summary>The area's name.</summary>
    public string Name { get; }

    private Dictionary<string, object>? Values => CommonData.Store.GetValueOrDefault(Name);

    /// <summary>Whether the area exists (see <see cref="CommonDataAreas.Contains"/>).</summary>
    public bool Exists => CommonData.Store.ContainsKey(Name);

    /// <summary>
    /// SetAreaCommonData: sets <paramref name="key"/> to a number, bool, string, or an array or list of those (<c>int[]</c>,
    /// <c>List&lt;string&gt;</c>, <c>object[]</c> mixing kinds, arrays of arrays ...); makes the area if needed. What is stored is a copy.
    /// </summary>
    public void Set(string key, object value)
    {
        CommonData.Validate(value);
        if (!CommonData.Store.TryGetValue(Name, out var values)) CommonData.Store[Name] = values = new(StringComparer.Ordinal);
        values[key] = CommonData.Normalize(value);
    }

    /// <summary>
    /// GetAreaCommonData: the value of <paramref name="key"/> as a <typeparamref name="T"/>, or <paramref name="fallback"/> if it is
    /// missing or of another type. A number converts to any numeric type; an array to an array of the items' type (<c>Get("stages",
    /// Array.Empty&lt;int&gt;())</c>), a <c>List&lt;T&gt;</c> or a list interface, as a copy, and to the fallback if any item is not of that type.
    /// </summary>
    public T Get<T>(string key, T fallback) => CommonData.Get(Values, key, fallback);

    /// <summary>IsExistAreaCommonData.</summary>
    public bool Contains(string key) => Values?.ContainsKey(key) == true;

    /// <summary>DeleteAreaCommonData: removes <paramref name="key"/>; false if it was not there.</summary>
    public bool Remove(string key) => Values?.Remove(key) == true;

    /// <summary>GetCommonDataValueKeyList: every key (empty when the area does not exist).</summary>
    public IReadOnlyCollection<string> Keys => Values is { } values ? [.. values.Keys] : [];

    /// <summary>ClearAreaCommonData: forgets the whole area.</summary>
    public void Clear() => CommonData.Store.Remove(Name);

    /// <summary>
    /// SaveCommonDataAreaA1 (no path: the file is <see cref="CommonData.DefaultPath"/>) / SaveCommonDataAreaA2 (<paramref name="path"/>):
    /// writes the area to a file, creating its folder. Throws an <see cref="IOException"/> if it cannot be written.
    /// </summary>
    public void Save(string? path = null)
    {
        path ??= CommonData.DefaultPath(Name);
        if (Path.GetDirectoryName(Path.GetFullPath(path)) is { Length: > 0 } directory) Directory.CreateDirectory(directory);

        File.WriteAllBytes(path, CommonData.Encode(Values));
    }

    /// <summary>
    /// LoadCommonDataAreaA1 (no path: <see cref="CommonData.DefaultPath"/>) / LoadCommonDataAreaA2 (<paramref name="path"/>): replaces the
    /// area with the contents of a file; false (and the area untouched) if the file is missing or not valid.
    /// </summary>
    public bool Load(string? path = null)
    {
        byte[] bytes;
        try
        {
            bytes = File.ReadAllBytes(path ?? CommonData.DefaultPath(Name));
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            return false;
        }
        if (CommonData.Decode(bytes) is not { } loaded) return false;
        CommonData.Store[Name] = loaded;
        return true;
    }

    /// <summary>
    /// SaveCommonDataAreaToReplayFile: keeps the area, as it is now, in the replay the running stage records, so playing it back can
    /// start from the same values (<see cref="LoadFromReplay"/>). False when the stage records nothing, or the replay cannot hold it.
    /// </summary>
    public bool SaveToReplay()
    {
        if (StageRun.Active?.Replay is not { Playing: false } replay) return false;
        if (!replay.CommonData.ContainsKey(Name) && replay.CommonData.Count >= ReplayFile.MaxAreasPerStage) return false;

        byte[] bytes = CommonData.Encode(Values);
        if (bytes.Length > ReplayFile.MaxBlobBytes) return false;
        replay.CommonData[Name] = bytes;
        return true;
    }

    /// <summary>
    /// LoadCommonDataAreaFromReplayFile: replaces the area with what the running stage's replay kept of it (<see cref="SaveToReplay"/>);
    /// false (and the area untouched) when the stage has no replay or the replay kept no such area.
    /// </summary>
    public bool LoadFromReplay()
    {
        if (StageRun.Active?.Replay is not { } replay || !replay.CommonData.TryGetValue(Name, out byte[]? bytes)) return false;
        if (CommonData.Decode(bytes) is not { } loaded) return false;
        CommonData.Store[Name] = loaded;
        return true;
    }
}

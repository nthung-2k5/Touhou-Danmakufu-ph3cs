namespace Danmakufu.Host;

/// <summary>
/// Named values that outlive a script - the old <c>SetCommonData</c> / <c>SetAreaCommonData</c> family. Values live in areas and are
/// a number, a bool, a string or an array of those; every script of a game sees the same data, so a package script can hand
/// things to its stages. It stays when the game is played again, and goes when another game starts. An area can be saved to and loaded from a file.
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
/// <example>
/// <code>
/// CommonData.SetDefault("difficulty", 2);
/// int difficulty = CommonData.GetDefault("difficulty", 1);   // 1 if there is no such key
/// CommonDataArea scores = CommonData.Areas["scores"];
/// scores.Load();                                             // false if there is no file yet
/// scores.Set("best", Math.Max(Stage.Score, scores.Get("best", 0L)));
/// scores.Save();
/// </code>
/// </example>
public static class CommonData
{
    /// <summary>The name of the area the <c>...Default</c> functions work on.</summary>
    public const string DefaultArea = "default";

    internal const uint Magic = 0x43484E44; // "DNHC" little-endian
    // 2 added the exact numbers (Integer, Unsigned, Decimal); files of version 1 still load, their numbers all Number
    internal const int Version = 2;

    // Number is a double; Integer a long, Unsigned a ulong past long.MaxValue, Decimal a decimal
    internal enum Tag : byte { Number, Bool, Text, Array, Integer, Unsigned, Decimal }

    internal static readonly Dictionary<string, Dictionary<string, object>> Store = new(StringComparer.Ordinal);

    /// <summary>The named areas: <c>CommonData.Areas["Score"]</c> is the area called Score (it need not exist yet; the first <c>Set</c> makes it).</summary>
    public static CommonDataAreas Areas => default;

    /// <summary>
    /// The game's folder in <c>data/</c>, where <see cref="DefaultPath"/> puts its files. It is the name of the folder under
    /// <c>script/</c> of the script that was started (a package's stages share the package's), until you set another.
    /// </summary>
    public static string SaveName
    {
        get => s_saveName ?? GameName();
        set => s_saveName = value;
    }

    private static string? s_saveName; // what a script set, until the last script is gone

    // The engine's name for the game, once there is an engine (HostEntry connects it)
    internal static Func<string> GameName { get; set; } = () => "game";

    internal static unsafe string EngineGameName()
    {
        var bytes = new byte[1024];
        int count;
        fixed (byte* p = bytes) count = Dnh_System_CopyGameName(p, bytes.Length);
        return System.Text.Encoding.UTF8.GetString(bytes, 0, count);
    }

    private static string? s_storeGame; // whose data the store holds

    // A script is about to be loaded: the data of another game goes, that of the same one (played again, its next stage) stays
    internal static void EnterGame()
    {
        string game = GameName();
        if (s_storeGame is not null && s_storeGame != game) ClearAll();
        s_storeGame = game;
    }

    // The next script may be another game: it must not save under this one's name
    internal static void ForgetSaveName() => s_saveName = null;

    /// <summary>The file SaveCommonDataAreaA1 / LoadCommonDataAreaA1 use for <paramref name="area"/>: <c>data/{SaveName}/{area}.dat</c>, relative to the engine folder.</summary>
    public static string DefaultPath(string area) => $"data/{SaveName}/{area}.dat";

    // The file to load: DefaultPath, or while there is none, the one an older version saved. That was data/<SaveName>_common_<area>.dat,
    // with the name "game" for a script that did not set one.
    internal static string DefaultLoadPath(string area)
    {
        string path = DefaultPath(area);
        string old = $"data/{s_saveName ?? "game"}_common_{area}.dat";
        return !File.Exists(path) && File.Exists(old) ? old : path;
    }

    /// <summary>Forgets every area, the default one included.</summary>
    public static void ClearAll() => Store.Clear();

    // ---- The default area: the old SetCommonData(key, value) family, which has no area argument ----

    /// <summary>SetCommonData: sets <paramref name="key"/> of the default area to a number, enum, bool, string, or an array or list of those (see <see cref="CommonDataArea.Set"/>).</summary>
    /// <exception cref="ArgumentException"><paramref name="value"/> is null (an <see cref="ArgumentNullException"/>), of a type common data does not hold, or an array nested too deeply.</exception>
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

    // Numbers are kept exactly, in one form for each kind so that equal values give equal bytes: a whole number (any integer type, an
    // enum's number) as a long, or a ulong when it is past long.MaxValue; a decimal as a decimal; float and double as a double. Every
    // array or list is stored as a fresh object[], so a caller's array changed later does not change the data.
    internal static object Normalize(object value) => value switch
    {
        double or bool or string or long or decimal => value,
        ulong whole => whole <= long.MaxValue ? (long)whole : whole,
        float number => (double)number,
        Enum => Normalize(Convert.ChangeType(value, Enum.GetUnderlyingType(value.GetType()), System.Globalization.CultureInfo.InvariantCulture)),
        System.Collections.IList items => NormalizeList(items),
        _ => Convert.ToInt64(value, System.Globalization.CultureInfo.InvariantCulture), // the other integer types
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
            case sbyte or byte or short or ushort or int or uint or long or ulong or float or double or decimal or Enum:
                return;
            // arrays of any of these (int[], string[], object[], double[][] ...) and lists (List<T>, ImmutableArray<T> ...)
            case System.Collections.IList items when value is not System.Collections.IDictionary:
                if (depth >= MaxDepth) throw new ArgumentException($"CommonData arrays nest at most {MaxDepth} deep.", nameof(value));
                foreach (object? item in items) Validate(item, depth + 1);
                return;
            default:
                throw new ArgumentException($"CommonData holds numbers, enums, bools, strings and arrays or lists of those, not {value.GetType().Name}.", nameof(value));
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
            if (reader.ReadUInt32() != Magic || reader.ReadInt32() is not (1 or Version)) return null;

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
    /// A stored value as a <paramref name="type"/>: a number as any numeric type or enum (cut toward zero for the whole-number ones,
    /// and false if it does not fit), and an array as an array (<c>int[]</c>, <c>string[][]</c> ...), a <c>List&lt;T&gt;</c> or one
    /// of the list interfaces, each item converted the same way. Arrays always come out as copies. False if the value, or any item
    /// of it, is not of that type.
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
        if (value is double or long or ulong or decimal && target != typeof(object) && !target.IsInstanceOfType(value))
        {
            return TryConvertNumber(value, target, out result);
        }

        if (!type.IsInstanceOfType(value)) return false;
        result = value;
        return true;
    }

    // A stored number (double, long, ulong or decimal) as another numeric type or an enum: exact where the type can hold it, cut
    // toward zero for a whole-number type, false where it does not fit (300 as a byte, NaN as an int)
    private static bool TryConvertNumber(object number, Type target, out object? result)
    {
        result = null;
        if (target.IsEnum)
        {
            if (!TryConvertNumber(number, Enum.GetUnderlyingType(target), out object? underlying)) return false;
            result = Enum.ToObject(target, underlying!);
            return true;
        }

        TypeCode code = Type.GetTypeCode(target);
        bool whole = code is >= TypeCode.SByte and <= TypeCode.UInt64;
        if (!whole && code is not (TypeCode.Single or TypeCode.Double or TypeCode.Decimal)) return false;

        // A double as a decimal is the shortest text that reads back as that double (-2.9 is -2.9, not -2.8999999999999999...)
        if (code == TypeCode.Decimal && number is double fractional)
        {
            bool parsed = decimal.TryParse(fractional.ToString("R", System.Globalization.CultureInfo.InvariantCulture),
                System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out decimal exact);
            result = parsed ? exact : null;
            return parsed;
        }

        // Convert rounds to the nearest whole number: cut toward zero first, as a cast does
        object source = !whole ? number : number switch
        {
            double fraction => Math.Truncate(fraction),
            decimal fraction => decimal.Truncate(fraction),
            _ => number,
        };
        try
        {
            result = Convert.ChangeType(source, target, System.Globalization.CultureInfo.InvariantCulture);
            return true;
        }
        catch (OverflowException)
        {
            return false;
        }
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
            case long whole:
                writer.Write((byte)Tag.Integer);
                writer.Write(whole);
                break;
            case ulong whole:
                writer.Write((byte)Tag.Unsigned);
                writer.Write(whole);
                break;
            case decimal number:
                writer.Write((byte)Tag.Decimal);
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
            case Tag.Integer: return reader.ReadInt64();
            case Tag.Unsigned: return Normalize(reader.ReadUInt64()); // (one a file made by hand may hold under long.MaxValue)
            case Tag.Decimal: return reader.ReadDecimal();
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
/// <example>
/// <code>
/// CommonDataArea settings = CommonData.Areas["settings"];
/// settings.Load();
/// bool hints = settings.Get("hints", true);
/// settings.Set("hints", !hints);
/// settings.Save();
/// </code>
/// </example>
public readonly struct CommonDataArea
{
    internal CommonDataArea(string name) => Name = name ?? throw new ArgumentNullException(nameof(name));

    /// <summary>The area's name.</summary>
    public string Name { get; }

    private Dictionary<string, object>? Values => CommonData.Store.GetValueOrDefault(Name);

    /// <summary>Whether the area exists (see <see cref="CommonDataAreas.Contains"/>).</summary>
    public bool Exists => CommonData.Store.ContainsKey(Name);

    /// <summary>
    /// SetAreaCommonData: sets <paramref name="key"/> to a number, enum, bool, string, or an array or list of those (<c>int[]</c>,
    /// <c>List&lt;string&gt;</c>, <c>object[]</c> mixing kinds, arrays of arrays ...); makes the area if needed. What is stored is a copy.
    /// Numbers are kept exactly: a whole number of any integer type as a 64-bit integer (<see cref="long"/>, or <see cref="ulong"/>
    /// past <see cref="long.MaxValue"/>), a <see cref="decimal"/> as it is, <see cref="float"/> and <see cref="double"/> as a double;
    /// an enum as its number. Read as <c>object</c> (or in an <c>object[]</c>), a number comes back in that form.
    /// </summary>
    /// <exception cref="ArgumentException"><paramref name="value"/> is null (an <see cref="ArgumentNullException"/>), of a type common data does not hold, or an array nested too deeply.</exception>
    public void Set(string key, object value)
    {
        CommonData.Validate(value);
        if (!CommonData.Store.TryGetValue(Name, out var values)) CommonData.Store[Name] = values = new(StringComparer.Ordinal);
        values[key] = CommonData.Normalize(value);
    }

    /// <summary>
    /// GetAreaCommonData: the value of <paramref name="key"/> as a <typeparamref name="T"/>, or <paramref name="fallback"/> if it is
    /// missing or of another type. A number converts to any numeric type or enum that can hold it, cut toward zero for a whole-number
    /// type, and gives the fallback if it does not fit (300 as a <see cref="byte"/>); a number that is none of an enum's names comes
    /// back as it is, as a cast would give it. An array converts to an array of the items' type (<c>Get("stages",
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
    /// LoadCommonDataAreaA1 (no path: <see cref="CommonData.DefaultPath"/>, or a file an older version saved while there is none) / LoadCommonDataAreaA2 (<paramref name="path"/>): replaces the
    /// area with the contents of a file; false (and the area untouched) if the file is missing or not valid.
    /// </summary>
    public bool Load(string? path = null)
    {
        byte[] bytes;
        try
        {
            bytes = File.ReadAllBytes(path ?? CommonData.DefaultLoadPath(Name));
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

using System.Reflection;
using System.Reflection.Emit;
using System.Text;

namespace Danmakufu.Host.Tests;

// Scripts the catalog is expected to find in this very assembly.
[Script(ScriptType.Plural, Id = "fixture_full", Title = "Fixture Title", Text = "Fixture text", Image = "./preview.png",
    ReplayName = "Fx", Background = "bg.png", System = "sys.cs", Players = ["player_a", "player_b"])]
public sealed class CatalogFixtureFull : DanmakufuScript
{
    public override IEnumerable<Yield> MainLoop() { yield break; }
}

[Script(ScriptType.Stage, Title = "Hidden", Hidden = true)]
public sealed class CatalogFixtureHidden : DanmakufuScript
{
    public override IEnumerable<Yield> MainLoop() { yield break; }
}

[Script(ScriptType.Single, Title = "Plain")]
public sealed class CatalogFixturePlain : DanmakufuScript
{
    public override IEnumerable<Yield> MainLoop() { yield break; }
}

public class ScriptCatalogTests
{
    private static readonly string TestAssemblyPath = typeof(ScriptCatalogTests).Assembly.Location;

    private static List<ScriptEntry> EnumerateThisAssembly() =>
        ScriptCatalog.Enumerate(Path.GetDirectoryName(TestAssemblyPath)!, recursive: false)
            .Where(e => Path.GetFileName(e.AssemblyPath) == Path.GetFileName(TestAssemblyPath))
            .ToList();

    [Fact]
    public void Attribute_arguments_are_read_from_metadata_without_loading_the_type()
    {
        ScriptEntry entry = Assert.Single(EnumerateThisAssembly(), e => e.Id == "fixture_full");

        Assert.Equal(typeof(CatalogFixtureFull).FullName, entry.TypeName);
        Assert.Equal(ScriptType.Plural, entry.Type);
        Assert.Equal("Fixture Title", entry.Title);
        Assert.Equal("Fixture text", entry.Text);
        Assert.Equal("./preview.png", entry.Image);
        Assert.Equal("Fx", entry.ReplayName);
        Assert.Equal("bg.png", entry.Background);
        Assert.Equal("sys.cs", entry.System);
        Assert.Equal(["player_a", "player_b"], entry.Players);
    }

    [Fact]
    public void A_script_without_an_id_is_identified_by_its_class_name()
    {
        ScriptEntry entry = Assert.Single(EnumerateThisAssembly(), e => e.TypeName == typeof(CatalogFixturePlain).FullName);

        Assert.Equal(nameof(CatalogFixturePlain), entry.Id);
        Assert.Equal(ScriptType.Single, entry.Type);
        Assert.Equal("Plain", entry.Title);
        Assert.Empty(entry.Players);
        Assert.Equal("", entry.Text);
        Assert.False(entry.Hidden);
    }

    [Fact]
    public void A_hidden_script_is_found_and_says_so()
    {
        ScriptEntry entry = Assert.Single(EnumerateThisAssembly(), e => e.TypeName == typeof(CatalogFixtureHidden).FullName);

        Assert.True(entry.Hidden);
        Assert.EndsWith("\u001f1\u001e", Encoding.UTF8.GetString(ScriptCatalog.Serialize([entry])));
    }

    [Fact]
    public void Non_script_classes_and_native_files_are_ignored()
    {
        string dir = Directory.CreateTempSubdirectory("dnh_catalog").FullName;
        try
        {
            File.WriteAllBytes(Path.Combine(dir, "native.dll"), [0x4D, 0x5A, 0x00, 0x01, 0x02]); // not a managed assembly
            File.WriteAllText(Path.Combine(dir, "readme.txt"), "not a dll");
            File.Copy(TestAssemblyPath, Path.Combine(dir, "copy.dll"));

            List<ScriptEntry> found = ScriptCatalog.Enumerate(dir, recursive: false);

            Assert.All(found, e => Assert.EndsWith("copy.dll", e.AssemblyPath));
            Assert.Contains(found, e => e.Id == "fixture_full");
        }
        finally
        {
            Directory.Delete(dir, recursive: true);
        }
    }

    [Fact]
    public void Scripts_built_before_the_namespace_changed_are_left_out_and_reported()
    {
        string dir = Directory.CreateTempSubdirectory("dnh_catalog").FullName;
        try
        {
            string old = Path.Combine(dir, "old.dll");
            var assembly = new PersistedAssemblyBuilder(new AssemblyName("old"), typeof(object).Assembly);
            ModuleBuilder module = assembly.DefineDynamicModule("old");
            TypeBuilder attribute = module.DefineType("Danmakufu.Host.ScriptAttribute", TypeAttributes.Public, typeof(Attribute));
            ConstructorBuilder constructor = attribute.DefineDefaultConstructor(MethodAttributes.Public);
            attribute.CreateType();
            TypeBuilder script = module.DefineType("OldScript", TypeAttributes.Public);
            script.SetCustomAttribute(constructor, [1, 0, 0, 0]);
            script.CreateType();
            assembly.Save(old);

            var reported = new List<string>();
            Assert.Empty(ScriptCatalog.Enumerate(dir, recursive: false, reported.Add));
            string message = Assert.Single(reported);
            Assert.Contains(old, message);
            Assert.Contains("build them again", message);
        }
        finally
        {
            Directory.Delete(dir, recursive: true);
        }
    }

    [Fact]
    public void Enumerating_does_not_lock_the_files_it_reads()
    {
        string dir = Directory.CreateTempSubdirectory("dnh_catalog").FullName;
        try
        {
            string copy = Path.Combine(dir, "copy.dll");
            File.Copy(TestAssemblyPath, copy);

            ScriptCatalog.Enumerate(dir, recursive: false);

            File.Delete(copy); // would throw on Windows if the catalog held it open
            Assert.False(File.Exists(copy));
        }
        finally
        {
            Directory.Delete(dir, recursive: true);
        }
    }

    [Fact]
    public void Serialize_uses_the_record_and_field_separators_the_native_side_parses()
    {
        var entry = new ScriptEntry("a/b.dll", "N.T", ScriptType.Package, "id", "title", "text", "img", "rn", "bg", "sys", ["p1", "p2"]);
        var second = new ScriptEntry("c.dll", "U", ScriptType.Single, "u", "", "", "", "", "", "", []);

        string s = Encoding.UTF8.GetString(ScriptCatalog.Serialize([entry, second]));

        string[] records = s.Split('\x1e');
        Assert.Equal(3, records.Length); // two records, each terminated, so the last piece is empty
        Assert.Equal("", records[2]);

        string[] fields = records[0].Split('\x1f');
        Assert.Equal(["a/b.dll", "N.T", "3", "id", "title", "text", "img", "rn", "bg", "sys", "p1\x1dp2", "0"], fields);

        string[] empty = records[1].Split('\x1f');
        Assert.Equal(12, empty.Length);
        Assert.Equal("", empty[10]); // no players -> empty list field
    }

    [Fact]
    public void Serialize_round_trips_non_ascii_text_as_utf8()
    {
        var entry = new ScriptEntry("x.dll", "T", ScriptType.Single, "i", "東方弾幕風", "テキスト", "", "", "", "", []);

        string s = Encoding.UTF8.GetString(ScriptCatalog.Serialize([entry]));

        Assert.Contains("東方弾幕風", s);
        Assert.Contains("テキスト", s);
    }
}

using System.Reflection;
using System.Text;
using System.Xml.Linq;

namespace Danmakufu.ApiReference;

/// <summary>
/// Writes the C# API reference page (docs/scripting/csharp/api-reference.md) from the public API of Danmakufu.Host and the XML
/// documentation the compiler writes beside it. It only reflects over the assembly: nothing in it runs, so the natives (which only
/// resolve inside the engine) are never called.
/// </summary>
public static class ApiReferenceGenerator
{
    /// <summary>The page, relative to the repository root, with forward slashes.</summary>
    public const string OutputPath = "docs/scripting/csharp/api-reference.md";

    /// <summary>The command that rewrites the page, from the repository root.</summary>
    public const string Command = "dotnet run --project managed/Danmakufu.ApiReference";

    /// <summary>The Danmakufu.Host assembly this project was built against.</summary>
    public static Assembly HostAssembly => typeof(Danmakufu.Host.Shot).Assembly;

    /// <summary>The XML documentation of <paramref name="assembly"/>: the .xml file next to it.</summary>
    public static string DocumentationPath(Assembly assembly) => Path.ChangeExtension(assembly.Location, ".xml");

    /// <summary>The page for the Danmakufu.Host this project was built against.</summary>
    public static string Generate() => Generate(HostAssembly, DocumentationPath(HostAssembly));

    /// <summary>The page for <paramref name="assembly"/>, documented by the XML file at <paramref name="documentationPath"/>.</summary>
    /// <returns>The markdown, with <c>\n</c> line endings, ending in one newline.</returns>
    public static string Generate(Assembly assembly, string documentationPath)
    {
        if (!File.Exists(documentationPath))
            throw new FileNotFoundException($"No XML documentation next to {assembly.GetName().Name}: build it with GenerateDocumentationFile on.", documentationPath);
        return new PageWriter(assembly, XDocument.Load(documentationPath)).Write();
    }

    /// <summary>
    /// The repository root: the first folder at or above <paramref name="start"/> that holds managed/Danmakufu.slnx, or null.
    /// </summary>
    public static string? FindRepoRoot(string start)
    {
        for (var dir = new DirectoryInfo(Path.GetFullPath(start)); dir != null; dir = dir.Parent)
            if (File.Exists(Path.Combine(dir.FullName, "managed", "Danmakufu.slnx")))
                return dir.FullName;
        return null;
    }

    /// <summary>The text with CRLF line endings turned into LF, to compare a checked-out page with a generated one.</summary>
    public static string NormalizeLineEndings(string text) => text.Replace("\r\n", "\n");

    /// <summary>
    /// Compares the committed page under <paramref name="repoRoot"/> with a freshly generated one.
    /// </summary>
    /// <returns>Null when they match, otherwise why not (naming the command that rewrites the page).</returns>
    public static string? Check(string repoRoot)
    {
        var path = Path.Combine(repoRoot, OutputPath);
        if (!File.Exists(path))
            return $"{OutputPath} is missing: run `{Command}` from the repository root and commit the page.";
        var committed = NormalizeLineEndings(File.ReadAllText(path));
        var generated = Generate();
        if (committed == generated) return null;
        return $"{OutputPath} is stale (the public API or its doc comments changed since it was written; {FirstDifference(committed, generated)}): " +
               $"run `{Command}` from the repository root and commit the page.";
    }

    /// <summary>Writes the page under <paramref name="repoRoot"/>; false if it was already up to date.</summary>
    public static bool Write(string repoRoot)
    {
        var path = Path.Combine(repoRoot, OutputPath);
        var generated = Generate();
        if (File.Exists(path) && NormalizeLineEndings(File.ReadAllText(path)) == generated) return false;
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        File.WriteAllText(path, generated, new UTF8Encoding(encoderShouldEmitUTF8Identifier: false));
        return true;
    }

    private static string FirstDifference(string committed, string generated)
    {
        var a = committed.Split('\n');
        var b = generated.Split('\n');
        for (var i = 0; i < Math.Max(a.Length, b.Length); i++)
        {
            var x = i < a.Length ? a[i] : null;
            var y = i < b.Length ? b[i] : null;
            if (x == y) continue;
            static string Show(string? s) => s == null ? "(end of file)" : s.Length > 100 ? s[..100] + "..." : s;
            return $"first difference at line {i + 1}: committed \"{Show(x)}\", generated \"{Show(y)}\"";
        }
        return "they differ";
    }
}

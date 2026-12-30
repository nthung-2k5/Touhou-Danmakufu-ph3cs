using System;
using System.Collections.Generic;
using System.Collections.Immutable;
using System.Linq;
using System.Text;
using System.Threading;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.Text;

namespace Danmakufu.Analyzers.Assets;

/// <summary>
/// Writes the script's asset classes from the files build/Danmakufu.Host.targets hands the compiler (AdditionalFiles with a
/// DanmakufuAssetPath, the path the file is served at next to the DLL):
/// <list type="bullet">
/// <item><c>Assets</c>: one property per file, its full path (the DLL's folder + its path), in nested classes per folder:
/// <c>Assets.Title_png</c>, <c>Assets.Sfx.Shot_wav</c>.</item>
/// <item>per sprite animation (.anim), a class of its clip names and of the values its rules read: <c>ExRumiaAnim.Clips.Calm</c>,
/// <c>ExRumiaAnim.Values.Spell</c>.</item>
/// <item>per shot or item sheet (.toml) with named graphics, a class of their ids: <c>RumiaShots.Needle</c>.</item>
/// </list>
/// </summary>
[Generator(LanguageNames.CSharp)]
public sealed class AssetsGenerator : IIncrementalGenerator
{
    internal const string AssetPathMetadata = "build_metadata.AdditionalFiles.DanmakufuAssetPath";
    internal const string ClassNameMetadata = "build_metadata.AdditionalFiles.DanmakufuClassName";
    internal const string RootNamespaceProperty = "build_property.RootNamespace";
    internal const string AssetsClassProperty = "build_property.DanmakufuAssetsClass";

    private enum AssetKind { File, Animation, Sheet, OldSheet }

    private sealed record Asset(
        string Path,
        string FilePath,
        string? ClassName,
        AssetKind Kind,
        AnimationFile? Animation,
        SheetFile? Sheet,
        ImageSize? Size,
        bool Unreadable);

    private sealed record Settings(string? Namespace, string AssetsClass);

    public void Initialize(IncrementalGeneratorInitializationContext context)
    {
        IncrementalValuesProvider<Asset> assets = context.AdditionalTextsProvider
            .Combine(context.AnalyzerConfigOptionsProvider)
            .Select(static (pair, ct) => Read(pair.Left, pair.Right.GetOptions(pair.Left), ct))
            .Where(static asset => asset is not null)!;

        IncrementalValueProvider<Settings> settings = context.AnalyzerConfigOptionsProvider
            .Combine(context.CompilationProvider.Select(static (c, _) => c.AssemblyName))
            .Select(static (pair, _) =>
            {
                var global = pair.Left.GlobalOptions;
                string? ns = global.TryGetValue(RootNamespaceProperty, out string? root) && !string.IsNullOrWhiteSpace(root) ? root : pair.Right;
                string cls = global.TryGetValue(AssetsClassProperty, out string? name) && !string.IsNullOrWhiteSpace(name) ? name.Trim() : "Assets";
                return new Settings(ns is null ? null : NamespaceOf(ns), Identifiers.From(cls));
            });

        context.RegisterSourceOutput(assets.Collect().Combine(settings), static (spc, pair) => Emit(spc, pair.Left, pair.Right));
    }

    private static Asset? Read(AdditionalText text, Microsoft.CodeAnalysis.Diagnostics.AnalyzerConfigOptions options, CancellationToken ct)
    {
        if (!options.TryGetValue(AssetPathMetadata, out string? served) || string.IsNullOrWhiteSpace(served)) return null;
        string path = NormalizePath(served);
        if (path.Length == 0) return null;
        string? className = options.TryGetValue(ClassNameMetadata, out string? cls) && !string.IsNullOrWhiteSpace(cls) ? cls.Trim() : null;

        string extension = System.IO.Path.GetExtension(path);
        if (extension.Equals(".anim", StringComparison.OrdinalIgnoreCase))
        {
            string? content = TryGetText(text, ct);
            return new Asset(path, text.Path, className, AssetKind.Animation, content is null ? null : AnimationFile.Parse(content), null, null, content is null);
        }

        if (extension.Equals(".toml", StringComparison.OrdinalIgnoreCase))
        {
            string? content = TryGetText(text, ct);
            SheetFile? sheet = content is null ? null : SheetFile.Parse(content);
            if (sheet is not null) return new Asset(path, text.Path, className, AssetKind.Sheet, null, sheet, null, false);
        }

        if (extension.Equals(".txt", StringComparison.OrdinalIgnoreCase) && TryGetText(text, ct) is { } old && SheetFile.IsOldSheet(old))
        {
            return new Asset(path, text.Path, className, AssetKind.OldSheet, null, null, null, false);
        }

        return new Asset(path, text.Path, className, AssetKind.File, null, null, ImageSize.Of(text.Path), false);
    }

    private static string? TryGetText(AdditionalText text, CancellationToken ct)
    {
        try
        {
            return text.GetText(ct)?.ToString();
        }
        catch (Exception e) when (e is System.IO.IOException or UnauthorizedAccessException)
        {
            return null;
        }
    }

    // "assets\sfx\.\shot.wav" -> "sfx/shot.wav"; ".." is kept (a path outside the folder is still the path it is served at)
    internal static string NormalizePath(string path)
    {
        var parts = new List<string>();
        foreach (string part in path.Replace('\\', '/').Split('/'))
        {
            if (part.Length == 0 || part == ".") continue;
            if (part == ".." && parts.Count > 0 && parts[parts.Count - 1] != "..") parts.RemoveAt(parts.Count - 1);
            else parts.Add(part);
        }
        return string.Join("/", parts);
    }

    private static string NamespaceOf(string name)
    {
        IEnumerable<string> parts = name.Split('.').Select(p => p.Trim()).Where(p => p.Length > 0).Select(Identifiers.From);
        return string.Join(".", parts);
    }

    // ---- Writing the classes

    private sealed class Folder(string name, string path)
    {
        public string Name { get; } = name;
        public string Path { get; } = path;
        public SortedDictionary<string, Folder> Folders { get; } = new(StringComparer.Ordinal);
        public List<Asset> Files { get; } = [];
    }

    private static void Emit(SourceProductionContext spc, ImmutableArray<Asset> assets, Settings settings)
    {
        if (assets.IsDefaultOrEmpty) return;

        // One asset per path: the same file declared twice is one asset
        List<Asset> unique = assets
            .GroupBy(a => a.Path, StringComparer.Ordinal)
            .Select(g => g.First())
            .OrderBy(a => a.Path, StringComparer.Ordinal)
            .ToList();
        var paths = new HashSet<string>(unique.Select(a => a.Path), StringComparer.Ordinal);

        var root = new Folder(settings.AssetsClass, "");
        foreach (Asset asset in unique)
        {
            Folder folder = root;
            string[] parts = asset.Path.Split('/');
            for (int i = 0; i < parts.Length - 1; i++)
            {
                if (!folder.Folders.TryGetValue(parts[i], out Folder? sub))
                {
                    folder.Folders[parts[i]] = sub = new Folder(parts[i], string.Join("/", parts, 0, i + 1) + "/");
                }
                folder = sub;
            }
            folder.Files.Add(asset);
        }

        string prefix = settings.Namespace is null ? "global::" : "global::" + settings.Namespace + ".";
        var accessors = new Dictionary<string, string>(StringComparer.Ordinal); // asset path -> C# expression of its full path

        var sb = new StringBuilder();
        sb.AppendLine("// <auto-generated>");
        sb.AppendLine("// Written by Danmakufu.Analyzers (AssetsGenerator) from the script's assets: rebuilt with every build.");
        sb.AppendLine("// </auto-generated>");
        sb.AppendLine("#nullable enable");
        sb.AppendLine();
        if (settings.Namespace is not null)
        {
            sb.Append("namespace ").AppendLine(settings.Namespace);
            sb.AppendLine("{");
        }

        var types = new NameScope("");
        string assetsClass = types.Claim(settings.AssetsClass, out _);

        sb.AppendLine("/// <summary>");
        sb.AppendLine("/// The script's assets, the files next to its DLL: each property is a file's full path (the DLL's folder and the file's path");
        sb.AppendLine("/// in it), ready for <c>SetTexture</c>, <c>Animate</c>, <c>Sound.Create</c> and the rest. A folder is a class of its own.");
        sb.AppendLine("/// </summary>");
        AppendGenerated(sb);
        sb.Append("internal static partial class ").AppendLine(assetsClass);
        sb.AppendLine("{");
        sb.AppendLine("    // lower case: no generated name starts with a lower-case letter, so no file can hide it");
        sb.Append("    private static string folder => global::Danmakufu.Host.Scheduler.DirectoryOf(typeof(").Append(assetsClass).AppendLine(").Assembly);");
        WriteFolder(spc, sb, root, assetsClass, prefix + assetsClass, "    ", accessors);
        sb.AppendLine("}");

        var sizes = new Dictionary<string, ImageSize>(StringComparer.Ordinal); // asset path -> the picture's size, where it is known
        foreach (Asset asset in unique)
        {
            if (asset.Size is { } size) sizes[asset.Path] = size;
        }

        foreach (Asset asset in unique)
        {
            switch (asset.Kind)
            {
                case AssetKind.Animation:
                    WriteAnimation(spc, sb, asset, accessors[asset.Path], types, paths);
                    break;
                case AssetKind.Sheet:
                    CheckSheet(spc, asset, sizes);
                    WriteSheet(spc, sb, asset, accessors[asset.Path], types);
                    break;
                case AssetKind.OldSheet:
                    spc.ReportDiagnostic(Diagnostic.Create(Diagnostics.SheetOld, LocationOf(asset, 1), asset.Path));
                    break;
            }
        }

        if (settings.Namespace is not null) sb.AppendLine("}");
        spc.AddSource("DanmakufuAssets.g.cs", SourceText.From(sb.ToString(), Encoding.UTF8));
    }

    private static void WriteFolder(SourceProductionContext spc, StringBuilder sb, Folder folder, string typeName, string typePath,
        string indent, Dictionary<string, string> accessors)
    {
        var scope = new NameScope(typeName);
        var names = new List<(string Name, Folder? Sub, Asset? File)>();

        // Folders claim their names first, then the files
        foreach (Folder sub in folder.Folders.Values)
        {
            string name = scope.Claim(Identifiers.From(sub.Name), out bool renamed);
            if (renamed) ReportRenamed(spc, sub.Path, Identifiers.From(sub.Name), typeName, name);
            names.Add((name, sub, null));
        }
        foreach (Asset file in folder.Files)
        {
            string fileName = file.Path.Substring(file.Path.LastIndexOf('/') + 1);
            string wanted = Identifiers.From(fileName);
            string name = scope.Claim(wanted, out bool renamed);
            if (renamed) ReportRenamed(spc, file.Path, wanted, typeName, name);
            names.Add((name, null, file));
        }

        foreach ((string name, Folder? sub, Asset? file) in names)
        {
            if (file is not null)
            {
                sb.AppendLine();
                sb.Append(indent).Append("/// <summary><c>").Append(Xml(file.Path)).AppendLine("</c></summary>");
                sb.Append(indent).Append("public static string ").Append(name).Append(" => folder + ")
                  .Append(SymbolDisplay.FormatLiteral(file.Path, quote: true)).AppendLine(";");
                accessors[file.Path] = typePath + "." + name;
            }
            else
            {
                sb.AppendLine();
                sb.Append(indent).Append("/// <summary>The folder <c>").Append(Xml(sub!.Path)).AppendLine("</c>.</summary>");
                sb.Append(indent).Append("public static class ").AppendLine(name);
                sb.Append(indent).AppendLine("{");
                WriteFolder(spc, sb, sub!, name, typePath + "." + name, indent + "    ", accessors);
                sb.Append(indent).AppendLine("}");
            }
        }
    }

    private static void WriteAnimation(SourceProductionContext spc, StringBuilder sb, Asset asset, string accessor, NameScope types,
        HashSet<string> paths)
    {
        Location location = LocationOf(asset, 0);
        if (asset.Unreadable || asset.Animation is null)
        {
            spc.ReportDiagnostic(Diagnostic.Create(Diagnostics.AssetUnreadable, location, asset.Path, ClassNameOf(asset, "Anim")));
        }
        else if (asset.Animation.Error is not null)
        {
            string where = asset.Animation.ErrorLine > 0 ? "line " + asset.Animation.ErrorLine + ": " : "";
            spc.ReportDiagnostic(Diagnostic.Create(Diagnostics.AnimationInvalid, LocationOf(asset, asset.Animation.ErrorLine), asset.Path, where + asset.Animation.Error));
        }
        else if (asset.Animation.Texture is { } texture)
        {
            int slash = asset.Path.LastIndexOf('/');
            string resolved = NormalizePath((slash < 0 ? "" : asset.Path.Substring(0, slash + 1)) + texture);
            bool inside = !resolved.StartsWith("..", StringComparison.Ordinal) && !System.IO.Path.IsPathRooted(texture) && texture.IndexOf(':') < 0;
            if (inside && !paths.Contains(resolved))
            {
                spc.ReportDiagnostic(Diagnostic.Create(Diagnostics.AnimationTextureMissing, LocationOf(asset, asset.Animation.TextureLine), asset.Path, texture));
            }
        }

        string wanted = ClassNameOf(asset, "Anim");
        string cls = types.Claim(wanted, out bool renamed);
        if (renamed) ReportRenamed(spc, asset.Path, wanted, "the namespace", cls);

        AnimationFile? anim = asset.Animation is { Error: null } ok ? ok : null;
        var scope = new NameScope(cls);
        string pathName = scope.Claim("Path", out _);

        sb.AppendLine();
        sb.Append("/// <summary>The sprite animation <c>").Append(Xml(asset.Path))
          .AppendLine("</c>: its path, its clips (for <c>Anim.IsPlaying</c>) and the values its rules read (for <c>Anim.Set</c> and <c>Anim[...]</c>).</summary>");
        AppendGenerated(sb);
        sb.Append("internal static class ").AppendLine(cls);
        sb.AppendLine("{");
        sb.Append("    /// <summary>The file's full path, for <c>Animate</c>.</summary>").AppendLine();
        sb.Append("    public static string ").Append(pathName).Append(" => ").Append(accessor).AppendLine(";");

        if (anim is not null)
        {
            WriteNames(spc, sb, asset, cls, scope.Claim("Clips", out _), "The clips: <c>Anim.IsPlaying(...)</c>.", anim.Clips);
            if (anim.Values.Count > 0)
            {
                WriteNames(spc, sb, asset, cls, scope.Claim("Values", out _),
                    "The values its rules read that the script sets: <c>Anim.Set(...)</c>, <c>Anim[...]</c>.", anim.Values);
            }
        }
        sb.AppendLine("}");
    }

    private static void WriteNames(SourceProductionContext spc, StringBuilder sb, Asset asset, string owner, string cls, string summary,
        EquatableArray<string> names)
    {
        sb.AppendLine();
        sb.Append("    /// <summary>").Append(summary).AppendLine("</summary>");
        sb.Append("    public static class ").AppendLine(cls);
        sb.AppendLine("    {");
        var scope = new NameScope(cls);
        foreach (string name in names)
        {
            string wanted = Identifiers.From(name);
            string member = scope.Claim(wanted, out bool renamed);
            if (renamed) ReportRenamed(spc, name + " of " + asset.Path, wanted, owner + "." + cls, member);
            sb.Append("        /// <summary><c>").Append(Xml(name)).AppendLine("</c></summary>");
            sb.Append("        public const string ").Append(member).Append(" = ").Append(SymbolDisplay.FormatLiteral(name, quote: true)).AppendLine(";");
        }
        sb.AppendLine("    }");
    }

    private static void CheckSheet(SourceProductionContext spc, Asset asset, Dictionary<string, ImageSize> sizes)
    {
        SheetFile sheet = asset.Sheet!;
        foreach (SheetProblem problem in sheet.Problems)
        {
            spc.ReportDiagnostic(Diagnostic.Create(Diagnostics.SheetInvalid, LocationOf(asset, problem.Line), asset.Path, problem.Message));
        }
        foreach (SheetUnknownKey key in sheet.UnknownKeys)
        {
            string more = key.Count == 1 ? "" : " (" + key.Count + " times in this sheet)";
            spc.ReportDiagnostic(Diagnostic.Create(Diagnostics.SheetUnknownKey, LocationOf(asset, key.Line), asset.Path, key.Key, key.Block, more));
        }
        foreach (SheetRepeatedId id in sheet.RepeatedIds)
        {
            spc.ReportDiagnostic(Diagnostic.Create(Diagnostics.SheetRepeatedId, LocationOf(asset, id.Line), asset.Path, id.Id, id.FirstLine));
        }
        foreach (SheetMissingId graphic in sheet.MissingIds)
        {
            spc.ReportDiagnostic(Diagnostic.Create(Diagnostics.SheetMissingId, LocationOf(asset, graphic.Line), asset.Path, graphic.Name));
        }

        // A picture given from the game folder is not known here: only one beside the sheet is (PathProperty::ResolveFrom)
        if (sheet.Image is not { } image || !IsBeside(image)) return;
        string resolved = NormalizePath(asset.Path.Substring(0, asset.Path.LastIndexOf('/') + 1) + image);
        if (!sizes.TryGetValue(resolved, out ImageSize size)) return;
        foreach (SheetRect r in sheet.Rects)
        {
            if (Math.Min(r.Left, r.Right) >= 0 && Math.Min(r.Top, r.Bottom) >= 0
                && Math.Max(r.Left, r.Right) <= size.Width && Math.Max(r.Top, r.Bottom) <= size.Height) continue;
            spc.ReportDiagnostic(Diagnostic.Create(Diagnostics.SheetRectOutside, LocationOf(asset, r.Line), asset.Path,
                $"[{r.Left}, {r.Top}, {r.Right}, {r.Bottom}]", r.Id, image, $"{size.Width} x {size.Height}"));
        }
    }

    private static bool IsBeside(string path) =>
        path.StartsWith("./", StringComparison.Ordinal) || path.StartsWith("../", StringComparison.Ordinal);

    private static void WriteSheet(SourceProductionContext spc, StringBuilder sb, Asset asset, string accessor, NameScope types)
    {
        SheetFile sheet = asset.Sheet!;
        if (sheet.Entries.Count == 0) return; // a sheet without names: nothing to add to its path

        string wanted = ClassNameOf(asset, "");
        string cls = types.Claim(wanted, out bool renamed);
        if (renamed) ReportRenamed(spc, asset.Path, wanted, "the namespace", cls);

        var scope = new NameScope(cls);
        string pathName = scope.Claim("Path", out _);

        sb.AppendLine();
        sb.Append("/// <summary>The sheet <c>").Append(Xml(asset.Path)).AppendLine("</c>: its path and the ids of its named graphics.</summary>");
        AppendGenerated(sb);
        sb.Append("internal static class ").AppendLine(cls);
        sb.AppendLine("{");
        sb.AppendLine("    /// <summary>The file's full path, for <c>Shot.LoadEnemyShotData</c>, <c>Shot.LoadPlayerShotData</c> or <c>Item.LoadItemData</c>.</summary>");
        sb.Append("    public static string ").Append(pathName).Append(" => ").Append(accessor).AppendLine(";");

        foreach (SheetEntry entry in sheet.Entries)
        {
            string wantedMember = Identifiers.From(entry.Name);
            string member = scope.Claim(wantedMember, out bool memberRenamed);
            if (memberRenamed) ReportRenamed(spc, entry.Name + " of " + asset.Path, wantedMember, cls, member);
            sb.AppendLine();
            sb.Append("    /// <summary><c>").Append(Xml(entry.Name)).Append("</c>, id ").Append(entry.Id).Append(": ")
              .Append(Xml(entry.Look)).AppendLine(".</summary>");
            sb.Append("    public const int ").Append(member).Append(" = ").Append(entry.Id).AppendLine(";");
        }
        sb.AppendLine("}");
    }

    private static string ClassNameOf(Asset asset, string suffix)
    {
        if (asset.ClassName is not null) return Identifiers.From(asset.ClassName);
        string file = asset.Path.Substring(asset.Path.LastIndexOf('/') + 1);
        return Identifiers.From(System.IO.Path.GetFileNameWithoutExtension(file)) + suffix;
    }

    private static void ReportRenamed(SourceProductionContext spc, string what, string wanted, string where, string got) =>
        spc.ReportDiagnostic(Diagnostic.Create(Diagnostics.NameRenamed, Location.None, what, wanted, where, got));

    private static Location LocationOf(Asset asset, int line)
    {
        var position = new LinePosition(Math.Max(line - 1, 0), 0);
        return Location.Create(asset.FilePath, default, new LinePositionSpan(position, position));
    }

    private static void AppendGenerated(StringBuilder sb) =>
        sb.AppendLine("[global::System.CodeDom.Compiler.GeneratedCode(\"Danmakufu.Analyzers\", \"1.0.0\")]");

    private static string Xml(string text) => text.Replace("&", "&amp;").Replace("<", "&lt;").Replace(">", "&gt;");
}

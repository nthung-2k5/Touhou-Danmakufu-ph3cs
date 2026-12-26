using System.Collections.Immutable;
using System.Diagnostics.CodeAnalysis;
using System.Text;
using Danmakufu.Analyzers.Assets;
using Danmakufu.Analyzers.Replays;
using Danmakufu.Analyzers.Tasks;
using Danmakufu.Host;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CodeActions;
using Microsoft.CodeAnalysis.CodeFixes;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.Diagnostics;
using Microsoft.CodeAnalysis.Text;

namespace Danmakufu.Analyzers.Tests;

/// <summary>An asset as build/Danmakufu.Host.targets hands it to the compiler: its served path and its contents (null: missing file).
/// <c>File</c> is where it is on the disk, for a picture.</summary>
internal sealed record TestAsset(string Path, string? Content, string? ClassName = null, string? File = null);

/// <summary>Compiles snippets in memory against the real Danmakufu.Host, with the generator, the analyzers or a code fix.</summary>
internal static class Harness
{
    private static readonly ImmutableArray<MetadataReference> References = LoadReferences();

    private static ImmutableArray<MetadataReference> LoadReferences()
    {
        var paths = ((string)AppContext.GetData("TRUSTED_PLATFORM_ASSEMBLIES")!).Split(Path.PathSeparator).ToList();
        paths.Add(typeof(DanmakuTask).Assembly.Location);
        return [.. paths.Distinct().Select(p => (MetadataReference)MetadataReference.CreateFromFile(p))];
    }

    private static readonly CSharpParseOptions ParseOptions = new(LanguageVersion.Preview);

    // What ImplicitUsings gives a script project, and the API
    private const string Usings = """
        global using System;
        global using System.Collections.Generic;
        global using System.Linq;
        global using System.Threading.Tasks;
        global using Danmakufu.Host;

        """;

    public static CSharpCompilation Compile(params string[] sources) => CSharpCompilation.Create(
        "TestScript",
        [CSharpSyntaxTree.ParseText(Usings, ParseOptions, path: "Usings.cs"), .. sources.Select((s, i) => CSharpSyntaxTree.ParseText(s, ParseOptions, path: $"Script{i}.cs"))],
        References,
        new CSharpCompilationOptions(OutputKind.DynamicallyLinkedLibrary, nullableContextOptions: NullableContextOptions.Enable));

    // ---- The generator

    public sealed record GeneratorRun(Compilation Output, ImmutableArray<Diagnostic> GeneratorDiagnostics, string? Source)
    {
        /// <summary>The compiler's errors in the output: the generated code and the snippet that uses it.</summary>
        public IEnumerable<Diagnostic> Errors => Output.GetDiagnostics().Where(d => d.Severity == DiagnosticSeverity.Error);
    }

    public static GeneratorRun Generate(IEnumerable<TestAsset> assets, string source = "", string? rootNamespace = "TestScript",
        string? assetsClass = null)
    {
        var texts = new List<AdditionalText>();
        var options = new Dictionary<AdditionalText, Dictionary<string, string>>();
        foreach (TestAsset asset in assets)
        {
            var text = new TestAdditionalText(asset.File ?? "C:/project/assets/" + asset.Path, asset.Content);
            texts.Add(text);
            var metadata = new Dictionary<string, string> { [AssetsGenerator.AssetPathMetadata] = asset.Path };
            if (asset.ClassName is not null) metadata[AssetsGenerator.ClassNameMetadata] = asset.ClassName;
            options[text] = metadata;
        }

        var global = new Dictionary<string, string>();
        if (rootNamespace is not null) global[AssetsGenerator.RootNamespaceProperty] = rootNamespace;
        if (assetsClass is not null) global[AssetsGenerator.AssetsClassProperty] = assetsClass;

        GeneratorDriver driver = CSharpGeneratorDriver.Create(
            [new AssetsGenerator().AsSourceGenerator()], texts, ParseOptions, new TestOptionsProvider(global, options));
        driver = driver.RunGeneratorsAndUpdateCompilation(Compile(source), out Compilation output, out ImmutableArray<Diagnostic> diagnostics);

        GeneratorDriverRunResult result = driver.GetRunResult();
        string? generated = result.GeneratedTrees.FirstOrDefault()?.ToString();
        return new GeneratorRun(output, diagnostics, generated);
    }

    // ---- The common data generator

    public sealed record CommonDataRun(Compilation Output, ImmutableArray<Diagnostic> GeneratorDiagnostics, string[] Sources)
    {
        public IEnumerable<Diagnostic> Errors => Output.GetDiagnostics().Where(d => d.Severity == DiagnosticSeverity.Error);

        /// <summary>The compiled snippet, loaded into this process: it runs against the same Danmakufu.Host as the tests.</summary>
        public System.Reflection.Assembly Load()
        {
            using var stream = new MemoryStream();
            var result = Output.Emit(stream);
            Assert.True(result.Success, string.Join("\n", result.Diagnostics));
            return System.Reflection.Assembly.Load(stream.ToArray());
        }
    }

    private static int s_assemblies;

    public static CommonDataRun GenerateCommonData(string source)
    {
        CSharpCompilation compilation = Compile(source).WithAssemblyName("CommonDataScript" + Interlocked.Increment(ref s_assemblies));
        GeneratorDriver driver = CSharpGeneratorDriver.Create([new Danmakufu.Analyzers.Data.CommonDataGenerator().AsSourceGenerator()],
            parseOptions: ParseOptions);
        driver = driver.RunGeneratorsAndUpdateCompilation(compilation, out Compilation output, out ImmutableArray<Diagnostic> diagnostics);
        return new CommonDataRun(output, diagnostics, [.. driver.GetRunResult().GeneratedTrees.Select(t => t.ToString())]);
    }

    // ---- The analyzers

    private static readonly ImmutableArray<DiagnosticAnalyzer> Analyzers = [new TaskAnalyzer(), new ReplayAnalyzer(), new DiscardedTaskSuppressor()];

    /// <summary>
    /// Every diagnostic of <paramref name="source"/>, the compiler's warnings included, after the plug-in's suppressor: what the
    /// author sees, apart from the ones it hid.
    /// </summary>
    public static ImmutableArray<Diagnostic> AllVisible(string source)
    {
        CompilationWithAnalyzers compilation = Compile(source).WithAnalyzers(Analyzers,
            new CompilationWithAnalyzersOptions(new AnalyzerOptions([]), null, concurrentAnalysis: false, logAnalyzerExecutionTime: false, reportSuppressedDiagnostics: true));
        return [.. compilation.GetAllDiagnosticsAsync().Result.Where(d => !d.IsSuppressed && d.Severity >= DiagnosticSeverity.Warning)];
    }

    /// <summary>The plug-in's diagnostics (DMK...) on <paramref name="source"/>, which must otherwise compile.</summary>
    public static ImmutableArray<Diagnostic> Analyze(string source)
    {
        CSharpCompilation compilation = Compile(source);
        Diagnostic[] errors = [.. compilation.GetDiagnostics().Where(d => d.Severity == DiagnosticSeverity.Error)];
        Assert.True(errors.Length == 0, "The snippet does not compile:\n" + string.Join("\n", errors.Select(e => e.ToString())));

        return [.. compilation.WithAnalyzers(Analyzers).GetAnalyzerDiagnosticsAsync().Result
            .Where(d => d.Id.StartsWith("DMK", StringComparison.Ordinal))
            .OrderBy(d => d.Location.SourceSpan.Start)];
    }

    /// <summary>The ids of <see cref="Analyze"/>'s diagnostics, in source order.</summary>
    public static string[] Ids(string source) => [.. Analyze(source).Select(d => d.Id)];

    // ---- Code fixes

    /// <summary>The titles of the fixes <paramref name="fix"/> offers for the first <paramref name="id"/> diagnostic.</summary>
    public static async Task<string[]> FixTitlesAsync(string source, string id, CodeFixProvider fix)
    {
        (Document document, Diagnostic diagnostic) = await DocumentWithDiagnosticAsync(source, id);
        List<CodeAction> actions = await ActionsAsync(document, diagnostic, fix);
        return [.. actions.Select(a => a.Title)];
    }

    /// <summary><paramref name="source"/> after applying the fix titled <paramref name="title"/> (the first if null) to the first <paramref name="id"/> diagnostic.</summary>
    public static async Task<string> ApplyFixAsync(string source, string id, CodeFixProvider fix, string? title = null)
    {
        (Document document, Diagnostic diagnostic) = await DocumentWithDiagnosticAsync(source, id);
        List<CodeAction> actions = await ActionsAsync(document, diagnostic, fix);
        CodeAction action = title is null ? actions.First() : actions.Single(a => a.Title == title);

        ImmutableArray<CodeActionOperation> operations = await action.GetOperationsAsync(CancellationToken.None);
        Solution changed = operations.OfType<ApplyChangesOperation>().Single().ChangedSolution;
        SourceText text = await changed.GetDocument(document.Id)!.GetTextAsync();
        return text.ToString();
    }

    private static async Task<(Document, Diagnostic)> DocumentWithDiagnosticAsync(string source, string id)
    {
        var workspace = new AdhocWorkspace();
        ProjectId projectId = ProjectId.CreateNewId();
        Solution solution = workspace.CurrentSolution
            .AddProject(ProjectInfo.Create(projectId, VersionStamp.Default, "TestScript", "TestScript", LanguageNames.CSharp,
                compilationOptions: new CSharpCompilationOptions(OutputKind.DynamicallyLinkedLibrary, nullableContextOptions: NullableContextOptions.Enable),
                parseOptions: ParseOptions, metadataReferences: References))
            .AddDocument(DocumentId.CreateNewId(projectId), "Usings.cs", Usings)
            .AddDocument(DocumentId.CreateNewId(projectId), "Script.cs", source);
        Document document = solution.Projects.Single().Documents.Single(d => d.Name == "Script.cs");

        Compilation compilation = (await document.Project.GetCompilationAsync())!;
        ImmutableArray<Diagnostic> diagnostics = await compilation.WithAnalyzers(Analyzers).GetAnalyzerDiagnosticsAsync();
        Diagnostic diagnostic = diagnostics.Where(d => d.Id == id).OrderBy(d => d.Location.SourceSpan.Start).FirstOrDefault()
            ?? throw new InvalidOperationException($"No {id} in the snippet: " + string.Join(", ", diagnostics.Select(d => d.Id)));
        return (document, diagnostic);
    }

    private static async Task<List<CodeAction>> ActionsAsync(Document document, Diagnostic diagnostic, CodeFixProvider fix)
    {
        var actions = new List<CodeAction>();
        var context = new CodeFixContext(document, diagnostic, (action, _) => actions.Add(action), CancellationToken.None);
        await fix.RegisterCodeFixesAsync(context);
        return actions;
    }

    /// <summary>The text with line endings made \n, for comparing with a raw string literal.</summary>
    public static string Lf(string text) => text.Replace("\r\n", "\n");

    private sealed class TestAdditionalText(string path, string? content) : AdditionalText
    {
        public override string Path { get; } = path;

        public override SourceText? GetText(CancellationToken cancellationToken = default) =>
            content is null ? null : SourceText.From(content, Encoding.UTF8);
    }

    private sealed class TestOptions(Dictionary<string, string> values) : AnalyzerConfigOptions
    {
        public override bool TryGetValue(string key, [NotNullWhen(true)] out string? value) => values.TryGetValue(key, out value);
    }

    private sealed class TestOptionsProvider(Dictionary<string, string> global, Dictionary<AdditionalText, Dictionary<string, string>> files)
        : AnalyzerConfigOptionsProvider
    {
        private static readonly TestOptions None = new([]);

        public override AnalyzerConfigOptions GlobalOptions { get; } = new TestOptions(global);

        public override AnalyzerConfigOptions GetOptions(SyntaxTree tree) => None;

        public override AnalyzerConfigOptions GetOptions(AdditionalText textFile) =>
            files.TryGetValue(textFile, out Dictionary<string, string>? values) ? new TestOptions(values) : None;
    }
}

using Danmakufu.ApiReference;

namespace Danmakufu.Host.Tests;

/// <summary>
/// docs/scripting/csharp/api-reference.md is generated from the public API and its doc comments: it fails here (and so in CI) when
/// either changed and the page was not written again.
/// </summary>
public class ApiReferenceTests
{
    private static string RepoRoot() =>
        ApiReferenceGenerator.FindRepoRoot(AppContext.BaseDirectory)
        ?? ApiReferenceGenerator.FindRepoRoot(Environment.CurrentDirectory)
        ?? throw new InvalidOperationException("Cannot find the repository root (the folder that holds managed/Danmakufu.slnx).");

    [Fact]
    public void CommittedPageMatchesTheApi()
    {
        var path = Path.Combine(RepoRoot(), ApiReferenceGenerator.OutputPath);
        Assert.True(File.Exists(path), $"{ApiReferenceGenerator.OutputPath} is missing: run `{ApiReferenceGenerator.Command}` from the repository root.");

        var committed = ApiReferenceGenerator.NormalizeLineEndings(File.ReadAllText(path));
        var generated = ApiReferenceGenerator.Generate();
        Assert.True(committed == generated, ApiReferenceGenerator.Check(RepoRoot()) ?? "");
    }

    [Fact]
    public void PageIsDeterministic() => Assert.Equal(ApiReferenceGenerator.Generate(), ApiReferenceGenerator.Generate());

    [Fact]
    public void PageLinksOnlyToItsOwnAnchors()
    {
        var page = ApiReferenceGenerator.Generate();
        var anchors = System.Text.RegularExpressions.Regex.Matches(page, "<a id=\"([^\"]+)\"></a>").Select(m => m.Groups[1].Value).ToList();
        Assert.Equal(anchors.Count, anchors.Distinct().Count());
        var set = anchors.ToHashSet();
        var broken = System.Text.RegularExpressions.Regex.Matches(page, @"\]\(#([^)]+)\)").Select(m => m.Groups[1].Value).Where(a => !set.Contains(a)).Distinct().ToList();
        Assert.Empty(broken);
    }
}

using System.Text.RegularExpressions;
using Danmakufu.ApiReference;

namespace Danmakufu.Host.Tests;

/// <summary>
/// The pages in docs/scripting/csharp/api are generated from the public API and its doc comments: it fails here (and so in CI) when
/// either changed and the pages were not written again.
/// </summary>
public class ApiReferenceTests
{
    private static string RepoRoot() =>
        ApiReferenceGenerator.FindRepoRoot(AppContext.BaseDirectory)
        ?? ApiReferenceGenerator.FindRepoRoot(Environment.CurrentDirectory)
        ?? throw new InvalidOperationException("Cannot find the repository root (the folder that holds managed/Danmakufu.slnx).");

    [Fact]
    public void CommittedPagesMatchTheApi()
    {
        var problem = ApiReferenceGenerator.Check(RepoRoot());
        Assert.True(problem == null, problem);
    }

    [Fact]
    public void PagesAreDeterministic() => Assert.Equal(ApiReferenceGenerator.Generate(), ApiReferenceGenerator.Generate());

    [Fact]
    public void EveryTypeIsLinkedFromTheIndex()
    {
        var pages = ApiReferenceGenerator.Generate();
        var linked = Links(pages[ApiReferenceGenerator.IndexName]).ToHashSet();
        Assert.True(pages.Count > 1);
        Assert.DoesNotContain(pages.Keys, name => name != ApiReferenceGenerator.IndexName && !linked.Contains(name));
    }

    [Fact]
    public void PagesLinkOnlyToPagesAndAnchorsThatExist()
    {
        var pages = ApiReferenceGenerator.Generate();
        var anchors = new Dictionary<string, HashSet<string>>();
        foreach (var (name, page) in pages)
        {
            var ids = Regex.Matches(page, "<a id=\"([^\"]+)\"></a>").Select(m => m.Groups[1].Value).ToList();
            anchors[name] = [.. ids];
            Assert.Equal(ids.Count, anchors[name].Count);
        }

        var broken = new List<string>();
        foreach (var (name, page) in pages)
            foreach (var link in Links(page))
            {
                var parts = link.Split('#', 2);
                var target = parts[0].Length == 0 ? name : parts[0];
                if (!anchors.TryGetValue(target, out var ids) || (parts.Length == 2 && !ids.Contains(parts[1]))) broken.Add($"{name}: {link}");
            }
        Assert.Empty(broken);
    }

    /// <summary>The links of a page inside the reference: to another page, an anchor on it, or an anchor on the same page.</summary>
    private static IEnumerable<string> Links(string page) =>
        Regex.Matches(page, @"\]\(([\w-]*(?:\.md)?(?:#[^)]+)?)\)").Select(m => m.Groups[1].Value).Where(link => link.Contains(".md") || link.StartsWith('#'));
}

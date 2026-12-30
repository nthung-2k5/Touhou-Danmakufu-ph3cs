using System.Text.RegularExpressions;
using System.Xml.Linq;

namespace Danmakufu.Host.Tests;

public class ApiVersionTests
{
    [Theory]
    [InlineData("1.0", "1.0")]
    [InlineData("1.0", "1.3")] // an older script on a newer engine of the same major version
    [InlineData("1.3", "1.3")]
    public void A_script_runs_on_an_engine_with_its_api(string script, string engine)
    {
        Assert.Equal("", ApiVersion.Compare(Version.Parse(script), Version.Parse(engine)));
    }

    [Theory]
    [InlineData("1.4", "1.3", "use a newer engine")] // the script needs something this engine lacks
    [InlineData("2.0", "1.3", "use a newer engine")]
    [InlineData("1.0", "2.0", "build it again")] // the API changed under the script
    public void A_script_is_refused_by_an_engine_without_its_api(string script, string engine, string advice)
    {
        string why = ApiVersion.Compare(Version.Parse(script), Version.Parse(engine));
        Assert.Contains(advice, why);
        Assert.Contains(script, why);
    }

    [Fact]
    public void A_dll_without_the_host_or_that_cannot_be_read_is_not_refused()
    {
        Assert.Equal("", ApiVersion.Check(typeof(object).Assembly.Location)); // System.Private.CoreLib references nothing of ours
        Assert.Equal("", ApiVersion.Check(Path.Combine(Path.GetTempPath(), Guid.NewGuid() + ".dll")));
    }

    [Fact]
    public void The_tests_themselves_were_built_against_the_current_api()
    {
        Assert.Equal("", ApiVersion.Check(typeof(ApiVersionTests).Assembly.Location));
    }

    // Danmakufu.Version.props is the one place the version is written; the template names the SDK by version, so it must follow
    [Fact]
    public void The_template_asks_for_the_sdk_of_the_current_api_version()
    {
        string dotnet = AppContext.BaseDirectory;
        while (!File.Exists(Path.Combine(dotnet, "Danmakufu.Version.props")))
            dotnet = Path.GetDirectoryName(dotnet) ?? throw new FileNotFoundException("Danmakufu.Version.props is not above the test");

        string version = XDocument.Load(Path.Combine(dotnet, "Danmakufu.Version.props")).Descendants("DanmakufuApiVersion").Single().Value;
        Assert.Equal(Version.Parse(version), new Version(ApiVersion.Current.Major, ApiVersion.Current.Minor, ApiVersion.Current.Build));

        string project = File.ReadAllText(Path.Combine(dotnet, "data", "templates", "danmakufu-script", "MyScript.csproj"));
        Match sdk = Regex.Match(project, @"<Project Sdk=""Danmakufu\.Sdk/([^""]+)"">");
        Assert.True(sdk.Success, "MyScript.csproj does not use Danmakufu.Sdk");
        Assert.Equal(version, sdk.Groups[1].Value);
    }
}

using Danmakufu.ApiReference;

// Writes docs/scripting/csharp/api-reference.md; with --check, only says whether the committed page is up to date (exit 1 if not).
var check = args.Contains("--check");
var root = ApiReferenceGenerator.FindRepoRoot(Environment.CurrentDirectory) ?? ApiReferenceGenerator.FindRepoRoot(AppContext.BaseDirectory);
if (root == null)
{
    Console.Error.WriteLine("Cannot find the repository root (the folder that holds managed/Danmakufu.slnx): run this from inside the repository.");
    return 2;
}

if (check)
{
    var problem = ApiReferenceGenerator.Check(root);
    if (problem != null)
    {
        Console.Error.WriteLine(problem);
        return 1;
    }
    Console.WriteLine($"{ApiReferenceGenerator.OutputPath} is up to date.");
    return 0;
}

Console.WriteLine(ApiReferenceGenerator.Write(root)
    ? $"Wrote {ApiReferenceGenerator.OutputPath}."
    : $"{ApiReferenceGenerator.OutputPath} was already up to date.");
return 0;

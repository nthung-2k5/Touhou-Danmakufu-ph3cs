using Danmakufu.ApiReference;

// Writes the pages in docs/scripting/csharp/api; with --check, only says whether the committed pages are up to date (exit 1 if not).
var check = args.Contains("--check");
var root = ApiReferenceGenerator.FindRepoRoot(Environment.CurrentDirectory) ?? ApiReferenceGenerator.FindRepoRoot(AppContext.BaseDirectory);
if (root == null)
{
    Console.Error.WriteLine("Cannot find the repository root (the folder that holds extras/dotnet/Danmakufu.slnx): run this from inside the repository.");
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
    Console.WriteLine($"{ApiReferenceGenerator.OutputFolder} is up to date.");
    return 0;
}

var changed = ApiReferenceGenerator.Write(root);
Console.WriteLine(changed > 0
    ? $"{ApiReferenceGenerator.OutputFolder}: {changed} files changed."
    : $"{ApiReferenceGenerator.OutputFolder} was already up to date.");
return 0;

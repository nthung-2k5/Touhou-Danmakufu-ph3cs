using System.Reflection.Metadata;
using System.Reflection.PortableExecutable;

namespace Danmakufu.Host;

/// <summary>
/// Whether a script DLL was built against an API this engine has. The engine resolves Danmakufu.Host by name only, so without
/// this check a script built against a newer API would load and then fail with a MissingMethodException half-way through a
/// stage. The rule (see extras/dotnet/Danmakufu.Version.props): the same major version, and a minor version no newer than the engine's.
/// </summary>
internal static class ApiVersion
{
    private const string HostName = "Danmakufu.Host";

    /// <summary>This engine's API version (Danmakufu.Host's assembly version).</summary>
    internal static Version Current => typeof(ApiVersion).Assembly.GetName().Version ?? new Version(0, 0);

    /// <summary>
    /// Why the DLL at <paramref name="path"/> cannot run on this engine, or empty if it can. A DLL that does not reference
    /// Danmakufu.Host, or that cannot be read, is not this check's business (empty): loading it reports what is wrong.
    /// </summary>
    internal static string Check(string path)
    {
        try
        {
            using var stream = File.OpenRead(path);
            using var pe = new PEReader(stream);
            if (!pe.HasMetadata) return "";

            MetadataReader metadata = pe.GetMetadataReader();
            foreach (AssemblyReferenceHandle handle in metadata.AssemblyReferences)
            {
                AssemblyReference reference = metadata.GetAssemblyReference(handle);
                if (metadata.StringComparer.Equals(reference.Name, HostName)) return Compare(reference.Version, Current);
            }
            return "";
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or BadImageFormatException)
        {
            return "";
        }
    }

    /// <summary>Why a script built against API <paramref name="wanted"/> cannot run on API <paramref name="engine"/>, or empty.</summary>
    internal static string Compare(Version wanted, Version engine)
    {
        string script = $"{wanted.Major}.{wanted.Minor}";
        string own = $"{engine.Major}.{engine.Minor}";

        if (wanted.Major > engine.Major || (wanted.Major == engine.Major && wanted.Minor > engine.Minor))
            return $"it was built for version {script} of the scripting API and this engine has {own}: use a newer engine, or build the script with Danmakufu.Sdk {own}.x";
        if (wanted.Major < engine.Major)
            return $"it was built for version {script} of the scripting API and this engine has {own}: build it again with Danmakufu.Sdk {own}.x";
        return "";
    }
}

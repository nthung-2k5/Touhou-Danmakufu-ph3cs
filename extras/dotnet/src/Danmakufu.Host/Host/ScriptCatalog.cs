using System.Collections.Immutable;
using System.Reflection.Metadata;
using System.Reflection.PortableExecutable;
using System.Text;

namespace Danmakufu.Host;

/// <summary>One script found by <see cref="ScriptCatalog"/>.</summary>
/// <param name="AssemblyPath">The DLL it is in.</param>
/// <param name="TypeName">The full name of its class.</param>
/// <param name="Type">Its kind.</param>
/// <param name="Id">Its id (<see cref="ScriptAttribute.Id"/>, else the class name).</param>
/// <param name="Title"><see cref="ScriptAttribute.Title"/>.</param>
/// <param name="Text"><see cref="ScriptAttribute.Text"/>.</param>
/// <param name="Image"><see cref="ScriptAttribute.Image"/>.</param>
/// <param name="ReplayName"><see cref="ScriptAttribute.ReplayName"/>.</param>
/// <param name="Background"><see cref="ScriptAttribute.Background"/>.</param>
/// <param name="System"><see cref="ScriptAttribute.System"/>.</param>
/// <param name="Players"><see cref="ScriptAttribute.Players"/>.</param>
/// <param name="Hidden"><see cref="ScriptAttribute.Hidden"/>.</param>
public sealed record ScriptEntry(
    string AssemblyPath,
    string TypeName,
    ScriptType Type,
    string Id,
    string Title,
    string Text,
    string Image,
    string ReplayName,
    string Background,
    string System,
    string[] Players,
    bool Hidden = false);

/// <summary>
/// Finds [Script] classes in script assemblies by reading PE/CLI metadata directly (System.Reflection.Metadata) -
/// nothing is loaded into the runtime, no static constructor runs and no file stays locked.
/// </summary>
/// <remarks>Safe to call from any thread: it keeps no state. A DLL that cannot be read, or that is not .NET, has no scripts; it is not an error.</remarks>
public static class ScriptCatalog
{
    private const string AttributeNamespace = "Danmakufu";
    private const string OldAttributeNamespace = "Danmakufu.Host"; // until 2026-12-30
    private const string AttributeName = "ScriptAttribute";

    /// <summary>All scripts in every *.dll under <paramref name="directory"/> (recursive when asked).</summary>
    public static List<ScriptEntry> Enumerate(string directory, bool recursive) => Enumerate(directory, recursive, ScriptLog.Warning);

    /// <summary><paramref name="report"/> is told of each DLL whose scripts are left out because they need building again.</summary>
    internal static List<ScriptEntry> Enumerate(string directory, bool recursive, Action<string> report)
    {
        var result = new List<ScriptEntry>();
        if (!Directory.Exists(directory)) return result;

        var option = recursive ? SearchOption.AllDirectories : SearchOption.TopDirectoryOnly;
        foreach (string dll in Directory.EnumerateFiles(directory, "*.dll", option))
        {
            try
            {
                ReadAssembly(dll, result, report);
            }
            catch (Exception ex) when (ex is BadImageFormatException or IOException or InvalidOperationException or UnauthorizedAccessException)
            {
                // Native / non-managed DLLs and unreadable files are simply not scripts.
            }
        }
        return result;
    }

    private static void ReadAssembly(string path, List<ScriptEntry> result, Action<string> report)
    {
        using var stream = new MemoryStream(File.ReadAllBytes(path)); // no file lock
        using var pe = new PEReader(stream);
        if (!pe.HasMetadata) return;

        MetadataReader md = pe.GetMetadataReader();
        var provider = new AttributeTypeProvider();
        bool outdated = false;

        foreach (TypeDefinitionHandle typeHandle in md.TypeDefinitions)
        {
            TypeDefinition type = md.GetTypeDefinition(typeHandle);
            if (!type.GetDeclaringType().IsNil) continue; // nested types can't be created by name here

            foreach (CustomAttributeHandle attrHandle in type.GetCustomAttributes())
            {
                CustomAttribute attr = md.GetCustomAttribute(attrHandle);
                string? attributeNamespace = ScriptAttributeNamespace(md, attr);
                if (attributeNamespace == OldAttributeNamespace) outdated = true;
                if (attributeNamespace != AttributeNamespace) continue;

                CustomAttributeValue<string> value = attr.DecodeValue(provider);
                string ns = md.GetString(type.Namespace);
                string name = md.GetString(type.Name);
                string fullName = ns.Length > 0 ? ns + "." + name : name;

                var scriptType = value.FixedArguments.Length > 0 && value.FixedArguments[0].Value is int t ? (ScriptType)t : ScriptType.Single;
                string Str(string key) => Named(value, key) as string ?? "";

                string[] players = Named(value, "Players") is ImmutableArray<CustomAttributeTypedArgument<string>> arr
                    ? arr.Select(a => a.Value as string ?? "").ToArray()
                    : [];

                result.Add(new ScriptEntry(path, fullName, scriptType,
                    Str("Id") is { Length: > 0 } id ? id : name,
                    Str("Title"), Str("Text"), Str("Image"), Str("ReplayName"), Str("Background"), Str("System"), players,
                    Named(value, "Hidden") is true));
            }
        }

        // Such a DLL would otherwise drop out of the script list without a word: its version says nothing, as the API's stayed the same
        if (outdated)
            report($"The scripts in '{path}' are left out: they were built when the scripting API's namespace was {OldAttributeNamespace}. "
                + $"Replace it with {AttributeNamespace} in their source and build them again.");
    }

    private static object? Named(CustomAttributeValue<string> value, string name)
    {
        foreach (var arg in value.NamedArguments)
            if (arg.Name == name) return arg.Value;
        return null;
    }

    /// <summary>The namespace of the attribute, if it is one called ScriptAttribute; else null.</summary>
    private static string? ScriptAttributeNamespace(MetadataReader md, CustomAttribute attr)
    {
        switch (attr.Constructor.Kind)
        {
            case HandleKind.MemberReference:
                MemberReference member = md.GetMemberReference((MemberReferenceHandle)attr.Constructor);
                if (member.Parent.Kind != HandleKind.TypeReference) return null;
                TypeReference typeRef = md.GetTypeReference((TypeReferenceHandle)member.Parent);
                return md.GetString(typeRef.Name) == AttributeName ? md.GetString(typeRef.Namespace) : null;
            case HandleKind.MethodDefinition: // the attribute is defined in the same assembly (Danmakufu.Host itself)
                MethodDefinition method = md.GetMethodDefinition((MethodDefinitionHandle)attr.Constructor);
                TypeDefinition declaring = md.GetTypeDefinition(method.GetDeclaringType());
                return md.GetString(declaring.Name) == AttributeName ? md.GetString(declaring.Namespace) : null;
            default:
                return null;
        }
    }

    /// <summary>Flat UTF-8 encoding used across the native boundary: records end with 0x1E, fields are separated by 0x1F, array items by 0x1D.</summary>
    public static byte[] Serialize(IEnumerable<ScriptEntry> entries)
    {
        var sb = new StringBuilder();
        foreach (ScriptEntry e in entries)
        {
            sb.Append(e.AssemblyPath).Append('\x1f')
              .Append(e.TypeName).Append('\x1f')
              .Append((int)e.Type).Append('\x1f')
              .Append(e.Id).Append('\x1f')
              .Append(e.Title).Append('\x1f')
              .Append(e.Text).Append('\x1f')
              .Append(e.Image).Append('\x1f')
              .Append(e.ReplayName).Append('\x1f')
              .Append(e.Background).Append('\x1f')
              .Append(e.System).Append('\x1f')
              .Append(string.Join('\x1d', e.Players)).Append('\x1f')
              .Append(e.Hidden ? '1' : '0')
              .Append('\x1e');
        }
        return Encoding.UTF8.GetBytes(sb.ToString());
    }

    // Decodes attribute blobs without any types being loaded: types are represented by their names.
    private sealed class AttributeTypeProvider : ICustomAttributeTypeProvider<string>
    {
        public string GetPrimitiveType(PrimitiveTypeCode typeCode) => typeCode.ToString();
        public string GetSystemType() => "System.Type";
        public string GetSZArrayType(string elementType) => elementType + "[]";
        public string GetTypeFromDefinition(MetadataReader reader, TypeDefinitionHandle handle, byte rawTypeKind) => "def";
        public string GetTypeFromReference(MetadataReader reader, TypeReferenceHandle handle, byte rawTypeKind) => "ref";
        public string GetTypeFromSerializedName(string name) => name;
        public bool IsSystemType(string type) => type == "System.Type";
        public PrimitiveTypeCode GetUnderlyingEnumType(string type) => PrimitiveTypeCode.Int32; // ScriptType is int-based
    }
}

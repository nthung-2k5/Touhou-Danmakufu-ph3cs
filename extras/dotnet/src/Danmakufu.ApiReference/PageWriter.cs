using System.Reflection;
using System.Runtime.CompilerServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Xml.Linq;

namespace Danmakufu.ApiReference;

/// <summary>Builds the pages: an index of the types, then one page per type with its members.</summary>
internal sealed partial class PageWriter
{
    private const BindingFlags Declared = BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly;

    private readonly Assembly _assembly;
    private readonly Dictionary<string, XElement> _docs = new(StringComparer.Ordinal);
    private readonly Signatures _signatures = new();
    private readonly List<Type> _types;
    private readonly Dictionary<Type, string> _typePages = [];
    private readonly Dictionary<MemberInfo, string> _memberAnchors = [];
    private readonly Dictionary<Type, List<MemberInfo>> _members = [];
    private readonly Dictionary<string, Target> _targets = new(StringComparer.Ordinal);
    private readonly StringBuilder _out = new();
    private Type? _current;

    /// <summary>Where a documentation ID links to (a type's page, or a member's anchor on it), and the name it shows.</summary>
    private sealed record Target(Type Owner, string? Anchor, string? Member);

    public PageWriter(Assembly assembly, XDocument documentation)
    {
        _assembly = assembly;
        foreach (var member in documentation.Root?.Element("members")?.Elements("member") ?? [])
            if (member.Attribute("name")?.Value is { } id)
                _docs[id] = member;

        _types = assembly.GetExportedTypes()
            .Where(t => !t.Name.Contains('<') && !t.IsDefined(typeof(CompilerGeneratedAttribute), false))
            .OrderBy(TypeTitle, StringComparer.OrdinalIgnoreCase).ThenBy(TypeTitle, StringComparer.Ordinal)
            .ToList();

        // page names and anchors are handed out in order, so a clash always resolves the same way; the index has its name already
        var pages = new HashSet<string>(StringComparer.Ordinal) { "readme", "index" };
        foreach (var type in _types)
        {
            var page = Unique(pages, Slug(string.Join("-", DocIds.Nesting(type).Select(t => t.Name.Replace('`', '-')))));
            _typePages[type] = page + ".md";
            _targets[DocIds.Of(type)] = new Target(type, null, null);
            var anchors = new HashSet<string>(StringComparer.Ordinal);
            var members = Members(type).ToList();
            _members[type] = members;
            var anchored = type.IsEnum ? type.GetFields(BindingFlags.Public | BindingFlags.Static).Where(f => f.IsLiteral).OrderBy(f => f.MetadataToken).Cast<MemberInfo>() : members;
            foreach (var member in anchored)
            {
                var memberAnchor = Unique(anchors, page + "-" + Slug(MemberTitle(member)));
                _memberAnchors[member] = memberAnchor;
                _targets[DocIds.Of(member)] = new Target(type, memberAnchor, MemberTitle(member));
            }
        }
    }

    /// <summary>Every page by its file name in the reference's folder.</summary>
    public SortedDictionary<string, string> Write()
    {
        var pages = new SortedDictionary<string, string>(StringComparer.Ordinal) { [ApiReferenceGenerator.IndexName] = Page(Index) };
        foreach (var type in _types) pages[_typePages[type]] = Page(() => TypePage(type));
        return pages;
    }

    private string Page(Action write)
    {
        _out.Clear();
        write();
        var text = _out.ToString().Replace("\r\n", "\n");
        return ExtraBlankLines().Replace(text, "\n\n").TrimEnd('\n') + "\n";
    }

    private void Heading(string title)
    {
        _out.Append("# ").Append(title).Append("\n\n");
        _out.Append(ApiReferenceGenerator.Marker).Append(" from the Danmakufu.Host assembly and its XML documentation - ")
            .Append("do not edit by hand; edit the doc comments in extras/dotnet/src/Danmakufu.Host and run: ")
            .Append(ApiReferenceGenerator.Command).Append(" -->\n\n");
    }

    // ---- what is on the page ----

    private static TypeKind KindOf(Type type)
    {
        if (type.IsEnum) return TypeKind.Enum;
        if (type.IsInterface) return TypeKind.Interface;
        if (type.BaseType == typeof(MulticastDelegate)) return TypeKind.Delegate;
        if (type.IsValueType)
        {
            if (type.CustomAttributes.Any(a => a.AttributeType.Name == "UnionAttribute")) return TypeKind.Union;
            var printMembers = type.GetMethod("PrintMembers", Declared);
            return printMembers != null && printMembers.IsDefined(typeof(CompilerGeneratedAttribute), false) ? TypeKind.RecordStruct : TypeKind.Struct;
        }
        return type.GetMethod("<Clone>$", Declared) != null ? TypeKind.Record : TypeKind.Class;
    }

    private IEnumerable<MemberInfo> Members(Type type)
    {
        var kind = KindOf(type);
        if (kind is TypeKind.Delegate or TypeKind.Enum) yield break;
        foreach (var member in type.GetMembers(Declared))
        {
            if (member.IsDefined(typeof(CompilerGeneratedAttribute), false)) continue;
            var keep = member switch
            {
                ConstructorInfo c => !c.IsStatic && Signatures.Visible(c),
                MethodInfo m => (!m.IsSpecialName || m.Name.StartsWith("op_", StringComparison.Ordinal)) && Signatures.Visible(m),
                PropertyInfo p => Signatures.Visible(p.GetMethod) || Signatures.Visible(p.SetMethod),
                FieldInfo f => !f.IsSpecialName && (f.IsPublic || ((f.IsFamily || f.IsFamilyOrAssembly) && !type.IsSealed)),
                EventInfo e => Signatures.Visible(e.AddMethod),
                _ => false,
            };
            if (keep) yield return member;
        }
    }

    private static int GroupOrder(MemberInfo member) => member switch
    {
        ConstructorInfo => 0,
        FieldInfo => 1,
        PropertyInfo => 2,
        EventInfo => 3,
        MethodInfo m when m.Name.StartsWith("op_", StringComparison.Ordinal) => 5,
        _ => 4,
    };

    private static readonly string[] GroupTitles = ["Constructors", "Fields", "Properties", "Events", "Methods", "Operators"];

    private string TypeTitle(Type type) =>
        string.Join(".", DocIds.Nesting(type).Select(Signatures.DeclaredName));

    private static string MemberTitle(MemberInfo member) => member switch
    {
        ConstructorInfo c => DocIds.StripArity(c.DeclaringType!.Name),
        PropertyInfo p when p.GetIndexParameters().Length > 0 => "this[]",
        MethodInfo { Name: "op_Implicit" or "op_Explicit" } m => (m.Name == "op_Implicit" ? "implicit" : "explicit") + " operator",
        MethodInfo m when m.Name.StartsWith("op_", StringComparison.Ordinal) => "operator " + m.Name[3..],
        _ => member.Name,
    };

    private static string Unique(HashSet<string> taken, string name)
    {
        var candidate = name;
        for (var i = 2; !taken.Add(candidate); i++) candidate = name + "-" + i;
        return candidate;
    }

    private static string Slug(string text) => NonSlug().Replace(text.ToLowerInvariant(), "-").Trim('-');

    // ---- the index ----

    private void Index()
    {
        _current = null;
        Heading("C# API reference");
        _out.Append("Every public type of `Danmakufu.Host`, the assembly C# scripts compile against. Each has a page with its members and ")
            .Append("their documentation comments, grouped by kind, then sorted by name.\n\n");
        (string Title, TypeKind[] Kinds)[] groups =
        [
            ("Classes", [TypeKind.Class]),
            ("Records and structs", [TypeKind.Record, TypeKind.RecordStruct, TypeKind.Struct, TypeKind.Union]),
            ("Enums", [TypeKind.Enum]),
            ("Interfaces", [TypeKind.Interface]),
            ("Delegates", [TypeKind.Delegate]),
        ];
        foreach (var (title, kinds) in groups)
        {
            var types = _types.Where(t => kinds.Contains(KindOf(t))).ToList();
            if (types.Count == 0) continue;
            _out.Append("## ").Append(title).Append("\n\n| Type | What it is |\n| --- | --- |\n");
            foreach (var type in types)
            {
                var summary = Doc(type)?.Element("summary") is { } element ? FirstSentence(Render(element, singleLine: true)) : "";
                _out.Append("| [").Append(Escape(TypeTitle(type))).Append("](").Append(_typePages[type]).Append(") | ").Append(Cell(summary)).Append(" |\n");
            }
            _out.Append('\n');
        }
    }

    /// <summary>The markdown up to its first full stop that is not inside code, a link or brackets.</summary>
    private static string FirstSentence(string text)
    {
        var code = false;
        var depth = 0;
        for (var i = 0; i < text.Length; i++)
        {
            var c = text[i];
            if (c == '`') code = !code;
            else if (code) continue;
            else if (c is '(' or '[') depth++;
            else if (c is ')' or ']') depth--;
            else if (c == '.' && depth <= 0 && (i + 1 == text.Length || text[i + 1] == ' ')) return text[..(i + 1)];
        }
        return text;
    }

    // ---- one type ----

    private void TypePage(Type type)
    {
        _current = type;
        var kind = KindOf(type);
        var doc = Doc(type);

        Heading(Escape(TypeTitle(type)));
        _out.Append("[C# API reference](").Append(ApiReferenceGenerator.IndexName).Append(")\n\n");

        var baseList = new List<Type>();
        if (type.BaseType is { } baseType && baseType != typeof(object) && baseType != typeof(ValueType) && baseType != typeof(Enum)
            && baseType != typeof(MulticastDelegate))
            baseList.Add(baseType);
        var interfaces = OwnInterfaces(type);
        baseList.AddRange(interfaces);
        Code(_signatures.TypeDeclaration(type, kind, baseList));

        var facts = new List<string> { "**" + KindLabel(type, kind) + "**" };
        if (baseList.Count > 0 && !type.IsInterface && baseList[0] == type.BaseType) facts.Add("base " + TypeLink(type.BaseType!));
        if (interfaces.Count > 0) facts.Add((type.IsInterface ? "extends " : "implements ") + string.Join(", ", interfaces.Select(TypeLink)));
        if (kind == TypeKind.Union)
            facts.Add("cases " + string.Join(", ", Signatures.UnionCases(type).Select(c => TypeLink(c.GetParameters()[0].ParameterType))));
        var derived = _types.Where(t => t.BaseType is { } b && (b.IsGenericType ? b.GetGenericTypeDefinition() : b) == type).ToList();
        if (derived.Count > 0) facts.Add("derived " + string.Join(", ", derived.Select(TypeLink)));
        _out.Append(string.Join(" · ", facts)).Append("\n\n");

        Paragraphs(doc?.Element("summary"));
        Paragraphs(doc?.Element("remarks"));
        if (kind == TypeKind.Delegate)
        {
            var invoke = type.GetMethod("Invoke")!;
            Parameters(doc, invoke.GetParameters());
            Returns(doc, invoke.ReturnType);
        }
        TypeParameters(doc, type.GetGenericArguments().Skip(type.DeclaringType?.GetGenericArguments().Length ?? 0));
        Tail(doc);

        if (kind == TypeKind.Enum)
        {
            ConstantTable(type.GetFields(BindingFlags.Public | BindingFlags.Static).Where(f => f.IsLiteral));
            return;
        }

        var members = _members[type];
        if (Signatures.IsStatic(type) && members.Count > 0 && members.All(m => m is FieldInfo { IsLiteral: true })
            && !type.GetNestedTypes().Any())
        {
            _out.Append("## Constants\n\n");
            ConstantTable(members.Cast<FieldInfo>());
            return;
        }

        foreach (var group in members.GroupBy(GroupOrder).OrderBy(g => g.Key))
        {
            _out.Append("## ").Append(GroupTitles[group.Key]).Append("\n\n");
            var sorted = group
                .Select(m => (Member: m, Title: MemberTitle(m), Signature: _signatures.Member(m, type.IsInterface)))
                .OrderBy(m => m.Title, StringComparer.Ordinal)
                .ThenBy(m => ParameterCount(m.Member))
                .ThenBy(m => m.Signature, StringComparer.Ordinal);
            foreach (var (member, title, signature) in sorted) MemberSection(member, title, signature);
        }
    }

    private static int ParameterCount(MemberInfo member) => member switch
    {
        MethodBase m => m.GetParameters().Length,
        PropertyInfo p => p.GetIndexParameters().Length,
        _ => 0,
    };

    private static string KindLabel(Type type, TypeKind kind) => kind switch
    {
        TypeKind.Class when Signatures.IsStatic(type) => "Static class",
        TypeKind.Class when type.IsAbstract => "Abstract class",
        TypeKind.Class => "Class",
        TypeKind.Record => type.IsAbstract ? "Abstract record" : "Record",
        TypeKind.RecordStruct => "Record struct",
        TypeKind.Struct => "Struct",
        TypeKind.Union => "Union",
        TypeKind.Enum => type.IsDefined(typeof(FlagsAttribute), false) ? "Flags enum" : "Enum",
        TypeKind.Interface => "Interface",
        _ => "Delegate",
    };

    /// <summary>The interfaces a type names itself: not those its base type or its other interfaces bring along.</summary>
    private List<Type> OwnInterfaces(Type type)
    {
        var all = type.GetInterfaces();
        var inherited = new HashSet<Type>(type.BaseType?.GetInterfaces() ?? []);
        foreach (var i in all) foreach (var j in i.GetInterfaces()) inherited.Add(j);
        return all.Where(i => !inherited.Contains(i) && (i.IsPublic || i.IsNestedPublic))
            .OrderBy(i => _signatures.Name(i), StringComparer.Ordinal).ToList();
    }

    private void MemberSection(MemberInfo member, string title, string signature)
    {
        var doc = Doc(member);
        _out.Append("<a id=\"").Append(_memberAnchors[member]).Append("\"></a>\n\n");
        _out.Append("### ").Append(Escape(title)).Append("\n\n");
        Code(signature);

        var summary = doc?.Element("summary");
        // a primary constructor gets the type's summary: once on the page is enough
        if (!(member is ConstructorInfo && summary != null && Text(summary) == Text(Doc(member.DeclaringType!)?.Element("summary"))))
            Paragraphs(summary);
        Paragraphs(doc?.Element("value"));
        Paragraphs(doc?.Element("remarks"));
        if (member is MethodBase method)
        {
            if (method.IsGenericMethod) TypeParameters(doc, method.GetGenericArguments());
            Parameters(doc, method.GetParameters());
            if (method is MethodInfo info) Returns(doc, info.ReturnType);
        }
        else if (member is PropertyInfo property) Parameters(doc, property.GetIndexParameters());
        Exceptions(doc);
        Tail(doc);
    }

    private void ConstantTable(IEnumerable<FieldInfo> fields)
    {
        var rows = fields
            .Select(f => (Field: f, Value: f.GetRawConstantValue()))
            .OrderBy(r => r.Value is IConvertible c && r.Value is not string ? Convert.ToDecimal(c, System.Globalization.CultureInfo.InvariantCulture) : 0m)
            .ThenBy(r => r.Field.Name, StringComparer.Ordinal)
            .ToList();
        _out.Append("| Name | Value | Description |\n| --- | ---: | --- |\n");
        foreach (var (field, value) in rows)
        {
            var anchor = _memberAnchors[field];
            var shown = field.FieldType.IsEnum
                ? Convert.ToString(value, System.Globalization.CultureInfo.InvariantCulture) ?? ""
                : _signatures.Literal(value, field.FieldType);
            var description = Doc(field)?.Element("summary") is { } summary ? Render(summary, singleLine: true) : "";
            _out.Append("| <a id=\"").Append(anchor).Append("\"></a>`").Append(field.Name).Append("` | ")
                .Append(Cell(CodeSpan(shown))).Append(" | ").Append(Cell(description)).Append(" |\n");
        }
        _out.Append('\n');
    }

    private static string Cell(string text) => text.Replace("|", "\\|");

    private void Code(string code) => _out.Append("```csharp\n").Append(code).Append("\n```\n\n");

    // ---- doc parts ----

    private void Paragraphs(XElement? element)
    {
        if (element == null) return;
        var text = Render(element);
        if (text.Length > 0) _out.Append(text).Append("\n\n");
    }

    private void Labelled(string label, XElement? element)
    {
        if (element == null) return;
        var text = Render(element);
        if (text.Length == 0) return;
        // a label runs into a paragraph, but goes on a line of its own before a code block or a list
        _out.Append(StartsBlock(text) ? $"**{label}:**\n\n{text}" : $"**{label}:** {text}").Append("\n\n");
    }

    private static bool StartsBlock(string text) => text.StartsWith("```", StringComparison.Ordinal) || text.StartsWith("- ", StringComparison.Ordinal) || text.StartsWith("1. ", StringComparison.Ordinal);

    private void Returns(XElement? doc, Type returnType)
    {
        if (returnType != typeof(void)) Labelled("Returns", doc?.Element("returns"));
    }

    private void Parameters(XElement? doc, IEnumerable<ParameterInfo> parameters) =>
        NamedList("Parameters", doc, "param", parameters.Select(p => p.Name ?? ""));

    private void TypeParameters(XElement? doc, IEnumerable<Type> parameters) =>
        NamedList("Type parameters", doc, "typeparam", parameters.Select(p => p.Name));

    private void NamedList(string label, XElement? doc, string tag, IEnumerable<string> names)
    {
        if (doc == null) return;
        var items = new List<string>();
        foreach (var name in names)
        {
            var element = doc.Elements(tag).FirstOrDefault(e => e.Attribute("name")?.Value == name);
            if (element == null) continue;
            var text = Render(element);
            if (text.Length > 0) items.Add(ListItem("- ", CodeSpan(name) + ": " + text));
        }
        if (items.Count == 0) return;
        _out.Append("**").Append(label).Append(":**\n\n").Append(string.Join("\n", items)).Append("\n\n");
    }

    private void Exceptions(XElement? doc)
    {
        var items = new List<string>();
        foreach (var exception in doc?.Elements("exception") ?? [])
        {
            var cref = exception.Attribute("cref")?.Value;
            var name = cref != null ? Link(cref, null) : "";
            var text = Render(exception);
            items.Add(ListItem("- ", name + (text.Length > 0 ? ": " + text : "")));
        }
        if (items.Count > 0) _out.Append("**Throws:**\n\n").Append(string.Join("\n", items)).Append("\n\n");
    }

    private void Tail(XElement? doc)
    {
        foreach (var example in doc?.Elements("example") ?? []) Labelled("Example", example);
        var seeAlso = (doc?.Elements("seealso") ?? []).Select(e => Inline(e)).Where(s => s.Length > 0).ToList();
        if (seeAlso.Count > 0) _out.Append("**See also:** ").Append(string.Join(", ", seeAlso)).Append("\n\n");
    }

    private static string Text(XElement? element) => element == null ? "" : Whitespace().Replace(element.Value, " ").Trim();

    // ---- documentation lookup, with <inheritdoc/> ----

    private XElement? Doc(MemberInfo member) => Resolve(DocIds.Of(member), member, depth: 0);

    private XElement? Resolve(string id, MemberInfo? member, int depth)
    {
        if (depth > 8 || !_docs.TryGetValue(id, out var own)) return null;
        var inherit = own.Element("inheritdoc");
        if (inherit == null) return own;

        XElement? inherited = null;
        if (inherit.Attribute("cref")?.Value is { } cref) inherited = Resolve(cref, null, depth + 1);
        else if (member != null)
            foreach (var source in InheritSources(member))
                if ((inherited = Resolve(DocIds.Of(source), source, depth + 1)) != null) break;
        if (inherited == null) return own;

        // the member's own tags win over the inherited ones of the same kind
        var mine = own.Elements().Where(e => e.Name != "inheritdoc").ToList();
        var merged = new XElement("member", own.Attributes());
        foreach (var e in inherited.Elements())
            if (!mine.Any(m => m.Name == e.Name && (string?)m.Attribute("name") == (string?)e.Attribute("name")))
                merged.Add(e);
        merged.Add(mine);
        return merged;
    }

    /// <summary>Where <c>&lt;inheritdoc/&gt;</c> without a cref looks: the overridden member, then the interface members it implements.</summary>
    private static IEnumerable<MemberInfo> InheritSources(MemberInfo member)
    {
        switch (member)
        {
            case Type type:
                if (type.BaseType is { } b && b != typeof(object) && b != typeof(ValueType)) yield return b;
                foreach (var i in type.GetInterfaces()) yield return i;
                break;
            case MethodInfo method:
                var baseMethod = BaseMethod(method);
                if (baseMethod != null) yield return baseMethod;
                foreach (var target in InterfaceMethods(method)) yield return target;
                break;
            case PropertyInfo property:
                var accessor = property.GetMethod ?? property.SetMethod;
                if (accessor == null) break;
                var baseAccessor = BaseMethod(accessor);
                if (baseAccessor != null && PropertyOf(baseAccessor) is { } baseProperty) yield return baseProperty;
                foreach (var target in InterfaceMethods(accessor))
                    if (PropertyOf(target) is { } p) yield return p;
                break;
            case ConstructorInfo ctor when ctor.DeclaringType?.BaseType is { } baseType:
                var types = ctor.GetParameters().Select(p => p.ParameterType).ToArray();
                if (baseType.GetConstructor(BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance, types) is { } baseCtor) yield return baseCtor;
                break;
        }
    }

    private static MethodInfo? BaseMethod(MethodInfo method)
    {
        if (!method.IsVirtual || method.GetBaseDefinition() == method) return null;
        var types = method.GetParameters().Select(p => p.ParameterType).ToArray();
        for (var t = method.DeclaringType?.BaseType; t != null; t = t.BaseType)
            if (t.GetMethod(method.Name, Declared, types) is { } found) return found;
        return method.GetBaseDefinition();
    }

    private static IEnumerable<MethodInfo> InterfaceMethods(MethodInfo method)
    {
        var type = method.DeclaringType;
        if (type == null || type.IsInterface) yield break;
        foreach (var i in type.GetInterfaces())
        {
            InterfaceMapping map;
            try { map = type.GetInterfaceMap(i); } catch (Exception) { continue; }
            for (var k = 0; k < map.TargetMethods.Length; k++)
                if (map.TargetMethods[k] == method) yield return map.InterfaceMethods[k];
        }
    }

    private static PropertyInfo? PropertyOf(MethodInfo accessor) =>
        accessor.DeclaringType?.GetProperties(Declared).FirstOrDefault(p => p.GetMethod == accessor || p.SetMethod == accessor);

    // ---- links ----

    private string TypeLink(Type type)
    {
        var definition = type.IsGenericType ? type.GetGenericTypeDefinition() : type;
        var name = CodeSpan(_signatures.Name(type));
        return _typePages.TryGetValue(definition, out var page) ? $"[{name}]({page})" : name;
    }

    /// <summary>The link to a type's page or a member on it, from the page being written.</summary>
    private string Href(Target target) =>
        target.Anchor == null ? _typePages[target.Owner]
        : (target.Owner == _current ? "" : _typePages[target.Owner]) + "#" + target.Anchor;

    /// <summary>A <c>cref</c> as a link to its page, or as code when the reference does not have it.</summary>
    private string Link(string cref, string? text)
    {
        if (_targets.TryGetValue(cref, out var target))
        {
            var shown = text != null ? Escape(text)
                : CodeSpan(target.Member == null ? TypeTitle(target.Owner)
                    : target.Owner == _current ? target.Member : TypeTitle(target.Owner) + "." + target.Member);
            return $"[{shown}]({Href(target)})";
        }

        // not in the reference: a member of a type that is links to the type, anything else is just named
        var display = CrefDisplay(cref);
        var shownText = text != null ? Escape(text) : CodeSpan(display);
        var typeId = TypeOfMemberCref(cref);
        if (typeId != null && _targets.TryGetValue(typeId, out var owner)) return $"[{shownText}]({Href(owner)})";
        return shownText;
    }

    private static string? TypeOfMemberCref(string cref)
    {
        if (cref.Length < 2 || cref[1] != ':' || cref[0] == 'T') return null;
        var body = cref[2..];
        var paren = body.IndexOf('(');
        if (paren >= 0) body = body[..paren];
        var dot = body.LastIndexOf('.');
        return dot < 0 ? null : "T:" + body[..dot];
    }

    /// <summary>A readable name for a documentation ID: <c>M:System.String.Format(...)</c> is <c>String.Format</c>.</summary>
    private static string CrefDisplay(string cref)
    {
        if (cref.StartsWith("!:", StringComparison.Ordinal)) return cref[2..];
        var isType = cref.StartsWith("T:", StringComparison.Ordinal);
        var body = cref.Length > 2 && cref[1] == ':' ? cref[2..] : cref;
        var paren = body.IndexOf('(');
        if (paren >= 0) body = body[..paren];
        var tilde = body.IndexOf('~');
        if (tilde >= 0) body = body[..tilde];
        body = Arity().Replace(body, "");
        var parts = body.Split('.');
        var name = isType || parts.Length < 2 ? parts[^1] : parts[^2] + "." + parts[^1];
        return name.Replace("#ctor", "ctor");
    }

    // ---- XML to markdown ----

    /// <summary>
    /// The markdown for a documentation element: paragraphs separated by blank lines, or one line (for a table cell).
    /// </summary>
    private string Render(XElement element, bool singleLine = false)
    {
        var blocks = new List<string>();
        var paragraph = new StringBuilder();

        void Flush()
        {
            var text = Spaces().Replace(paragraph.ToString(), " ").Trim();
            if (text.Length > 0) blocks.Add(text);
            paragraph.Clear();
        }

        foreach (var node in element.Nodes())
        {
            if (node is XElement e && e.Name.LocalName is "para" or "code" or "list")
            {
                if (singleLine) { paragraph.Append(' ').Append(SingleLine(e)).Append(' '); continue; }
                Flush();
                var block = Block(e);
                if (block.Length > 0) blocks.Add(block);
            }
            else paragraph.Append(Inline(node));
        }
        Flush();
        return string.Join(singleLine ? " " : "\n\n", blocks);
    }

    private string Block(XElement e) => e.Name.LocalName switch
    {
        "para" => Render(e),
        "code" => CodeBlock(e.Value),
        _ => List(e),
    };

    private string SingleLine(XElement e) => e.Name.LocalName switch
    {
        "para" => Render(e, singleLine: true),
        "code" => CodeSpan(Whitespace().Replace(e.Value, " ").Trim()),
        _ => string.Join("; ", e.Elements("item").Select(i => ItemText(i, singleLine: true))),
    };

    private string List(XElement list)
    {
        var numbered = list.Attribute("type")?.Value == "number";
        var items = list.Elements("item").Select((item, i) => ListItem(numbered ? $"{i + 1}. " : "- ", ItemText(item, singleLine: false)));
        return string.Join("\n", items);
    }

    private string ItemText(XElement item, bool singleLine)
    {
        var term = item.Element("term");
        var description = item.Element("description");
        if (term == null && description == null) return Render(item, singleLine);
        var termText = term != null ? Render(term, singleLine: true) : "";
        var descriptionText = description != null ? Render(description, singleLine) : "";
        return termText.Length == 0 ? descriptionText : descriptionText.Length == 0 ? $"**{termText}**" : $"**{termText}**: {descriptionText}";
    }

    /// <summary>A list item: the marker, then the text with its later lines indented under the first.</summary>
    private static string ListItem(string marker, string text)
    {
        var indent = new string(' ', marker.Length);
        var lines = text.Split('\n').Select((line, i) => i == 0 ? marker + line : line.Length == 0 ? "" : indent + line);
        return string.Join("\n", lines);
    }

    private string Inline(XNode node)
    {
        switch (node)
        {
            case XText text: return Escape(Whitespace().Replace(text.Value, " "));
            case XElement e:
                var inner = string.Concat(e.Nodes().Select(Inline));
                switch (e.Name.LocalName)
                {
                    case "c": return CodeSpan(Whitespace().Replace(e.Value, " ").Trim());
                    case "see" or "seealso":
                        var innerText = e.Value.Trim().Length > 0 ? Whitespace().Replace(e.Value, " ").Trim() : null;
                        if (e.Attribute("cref")?.Value is { } cref) return Link(cref, innerText);
                        if (e.Attribute("langword")?.Value is { } word) return CodeSpan(word);
                        if (e.Attribute("href")?.Value is { } href) return $"[{(innerText != null ? Escape(innerText) : href)}]({href})";
                        return inner;
                    case "a" when e.Attribute("href")?.Value is { } link: return $"[{inner.Trim()}]({link})";
                    case "paramref" or "typeparamref": return CodeSpan(e.Attribute("name")?.Value ?? "");
                    case "b" or "strong": return inner.Trim().Length > 0 ? " **" + inner.Trim() + "** " : "";
                    case "i" or "em": return inner.Trim().Length > 0 ? " *" + inner.Trim() + "* " : "";
                    case "br": return "<br>";
                    case "inheritdoc": return "";
                    default: return inner;
                }
            default: return "";
        }
    }

    private static string CodeBlock(string code)
    {
        var lines = code.Replace("\r\n", "\n").Split('\n').Select(l => l.TrimEnd()).ToList();
        while (lines.Count > 0 && lines[0].Length == 0) lines.RemoveAt(0);
        while (lines.Count > 0 && lines[^1].Length == 0) lines.RemoveAt(lines.Count - 1);
        if (lines.Count == 0) return "";
        var indent = lines.Where(l => l.Length > 0).Min(l => l.Length - l.TrimStart().Length);
        var body = string.Join("\n", lines.Select(l => l.Length >= indent ? l[indent..] : l));
        var fence = body.Contains("```", StringComparison.Ordinal) ? "````" : "```";
        return $"{fence}csharp\n{body}\n{fence}";
    }

    private static string CodeSpan(string code)
    {
        if (code.Length == 0) return "";
        return code.Contains('`') ? "`` " + code + " ``" : "`" + code + "`";
    }

    /// <summary>Plain text made safe for markdown: no stray HTML, emphasis or code.</summary>
    private static string Escape(string text) =>
        text.Replace("&", "&amp;").Replace("<", "&lt;").Replace(">", "&gt;").Replace("*", "\\*").Replace("`", "\\`");

    [GeneratedRegex(@"\s+")] private static partial Regex Whitespace();
    [GeneratedRegex(@" {2,}")] private static partial Regex Spaces();
    [GeneratedRegex(@"\n{3,}")] private static partial Regex ExtraBlankLines();
    [GeneratedRegex(@"[^a-z0-9]+")] private static partial Regex NonSlug();
    [GeneratedRegex(@"`+\d+")] private static partial Regex Arity();
}

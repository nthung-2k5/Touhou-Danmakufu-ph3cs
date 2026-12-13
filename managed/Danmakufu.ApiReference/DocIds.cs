using System.Reflection;

namespace Danmakufu.ApiReference;

/// <summary>The documentation IDs the C# compiler writes into the XML file (<c>T:</c>, <c>M:</c>, <c>P:</c>, <c>F:</c>, <c>E:</c>).</summary>
internal static class DocIds
{
    public static string Of(Type type) => "T:" + Definition(type);

    public static string Of(MemberInfo member)
    {
        if (member is Type type) return Of(type);
        var owner = Definition(member.DeclaringType!);
        switch (member)
        {
            case MethodBase method:
            {
                var name = method is ConstructorInfo ? (method.IsStatic ? "#cctor" : "#ctor") : method.Name.Replace('.', '#');
                if (method.IsGenericMethod) name += "``" + method.GetGenericArguments().Length;
                var parameters = method.GetParameters();
                if (parameters.Length > 0) name += "(" + string.Join(",", parameters.Select(p => Reference(p.ParameterType))) + ")";
                if (method is MethodInfo info && method.Name is "op_Implicit" or "op_Explicit") name += "~" + Reference(info.ReturnType);
                return $"M:{owner}.{name}";
            }
            case PropertyInfo property:
            {
                var index = property.GetIndexParameters();
                var suffix = index.Length > 0 ? "(" + string.Join(",", index.Select(p => Reference(p.ParameterType))) + ")" : "";
                return $"P:{owner}.{property.Name.Replace('.', '#')}{suffix}";
            }
            case FieldInfo field: return $"F:{owner}.{field.Name}";
            case EventInfo @event: return $"E:{owner}.{@event.Name.Replace('.', '#')}";
            default: throw new NotSupportedException(member.GetType().Name);
        }
    }

    /// <summary>A type as it is declared: namespace, outer types and names with their arity (<c>Danmakufu.Host.Signal`1.Connection</c>).</summary>
    public static string Definition(Type type)
    {
        if (type.IsGenericType && !type.IsGenericTypeDefinition) type = type.GetGenericTypeDefinition();
        if (type.DeclaringType is { } outer) return Definition(outer) + "." + type.Name;
        return string.IsNullOrEmpty(type.Namespace) ? type.Name : type.Namespace + "." + type.Name;
    }

    /// <summary>A type as a parameter of a member: generic arguments in braces, <c>`0</c> / <c>``0</c> for type parameters.</summary>
    public static string Reference(Type type)
    {
        if (type.IsByRef) return Reference(type.GetElementType()!) + "@";
        if (type.IsPointer) return Reference(type.GetElementType()!) + "*";
        if (type.IsArray)
        {
            var element = Reference(type.GetElementType()!);
            return type.IsSZArray ? element + "[]" : element + "[" + string.Join(",", Enumerable.Repeat("0:", type.GetArrayRank())) + "]";
        }
        if (type.IsGenericParameter) return (type.DeclaringMethod != null ? "``" : "`") + type.GenericParameterPosition;
        if (!type.IsGenericType) return Definition(type);

        var arguments = type.GetGenericArguments();
        var parts = new List<string>();
        var used = 0;
        foreach (var level in Nesting(type.GetGenericTypeDefinition()))
        {
            var own = level.GetGenericArguments().Length - used;
            var name = StripArity(level.Name);
            if (own > 0)
            {
                name += "{" + string.Join(",", arguments.Skip(used).Take(own).Select(Reference)) + "}";
                used += own;
            }
            parts.Add(name);
        }
        var ns = type.Namespace;
        return (string.IsNullOrEmpty(ns) ? "" : ns + ".") + string.Join(".", parts);
    }

    /// <summary>The type and the types it is nested in, outermost first.</summary>
    public static List<Type> Nesting(Type type)
    {
        var chain = new List<Type>();
        for (var t = type; t != null; t = t.DeclaringType) chain.Insert(0, t);
        return chain;
    }

    public static string StripArity(string name)
    {
        var tick = name.IndexOf('`');
        return tick < 0 ? name : name[..tick];
    }
}

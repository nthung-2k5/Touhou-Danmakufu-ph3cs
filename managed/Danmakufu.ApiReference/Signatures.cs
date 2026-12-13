using System.Globalization;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Text;

namespace Danmakufu.ApiReference;

/// <summary>C# declarations of types and members, with the names a script writes (<c>int</c>, <c>string?</c>, <c>List&lt;T&gt;</c>).</summary>
internal sealed class Signatures
{
    private readonly NullabilityInfoContext _nullability = new();

    private static readonly Dictionary<Type, string> Keywords = new()
    {
        [typeof(bool)] = "bool", [typeof(byte)] = "byte", [typeof(sbyte)] = "sbyte", [typeof(char)] = "char",
        [typeof(decimal)] = "decimal", [typeof(double)] = "double", [typeof(float)] = "float", [typeof(int)] = "int",
        [typeof(uint)] = "uint", [typeof(nint)] = "nint", [typeof(nuint)] = "nuint", [typeof(long)] = "long",
        [typeof(ulong)] = "ulong", [typeof(short)] = "short", [typeof(ushort)] = "ushort", [typeof(object)] = "object",
        [typeof(string)] = "string", [typeof(void)] = "void",
    };

    private static readonly Dictionary<string, string> Operators = new()
    {
        ["op_Addition"] = "+", ["op_Subtraction"] = "-", ["op_Multiply"] = "*", ["op_Division"] = "/", ["op_Modulus"] = "%",
        ["op_UnaryNegation"] = "-", ["op_UnaryPlus"] = "+", ["op_LogicalNot"] = "!", ["op_OnesComplement"] = "~",
        ["op_Increment"] = "++", ["op_Decrement"] = "--", ["op_True"] = "true", ["op_False"] = "false",
        ["op_Equality"] = "==", ["op_Inequality"] = "!=", ["op_LessThan"] = "<", ["op_GreaterThan"] = ">",
        ["op_LessThanOrEqual"] = "<=", ["op_GreaterThanOrEqual"] = ">=", ["op_BitwiseAnd"] = "&", ["op_BitwiseOr"] = "|",
        ["op_ExclusiveOr"] = "^", ["op_LeftShift"] = "<<", ["op_RightShift"] = ">>", ["op_UnsignedRightShift"] = ">>>",
    };

    // ---- type names ----

    /// <summary>The name of a type as written in code, without nullability (for links and headings).</summary>
    public string Name(Type type) => Name(type, null, null);

    public string Name(Type type, NullabilityInfo? nullability, IList<string?>? tupleNames)
    {
        var index = 0;
        return Name(type, nullability, tupleNames, ref index);
    }

    private string Name(Type type, NullabilityInfo? n, IList<string?>? tupleNames, ref int tupleIndex)
    {
        if (type.IsByRef) return Name(type.GetElementType()!, n, tupleNames, ref tupleIndex);
        if (type.IsPointer) return Name(type.GetElementType()!, null, tupleNames, ref tupleIndex) + "*";
        if (type.IsArray)
        {
            var element = Name(type.GetElementType()!, n?.ElementType, tupleNames, ref tupleIndex);
            var rank = type.IsSZArray ? "[]" : "[" + new string(',', type.GetArrayRank() - 1) + "]";
            return element + rank + Question(type, n);
        }
        if (type.IsGenericParameter) return type.Name + Question(type, n);
        if (Nullable.GetUnderlyingType(type) is { } underlying)
            return Name(underlying, n?.GenericTypeArguments.FirstOrDefault(), tupleNames, ref tupleIndex) + "?";
        if (Keywords.TryGetValue(type, out var keyword)) return keyword + Question(type, n);

        var arguments = type.IsGenericType ? type.GetGenericArguments() : [];
        if (type.IsGenericType && type.Namespace == "System" && type.Name.StartsWith("ValueTuple`", StringComparison.Ordinal) && arguments.Length < 8)
        {
            // the names of a tuple's elements come first, then those of the tuples inside it (depth first)
            var names = new string?[arguments.Length];
            for (var i = 0; i < arguments.Length; i++)
                names[i] = tupleNames != null && tupleIndex + i < tupleNames.Count ? tupleNames[tupleIndex + i] : null;
            tupleIndex += arguments.Length;
            var elements = new List<string>();
            for (var i = 0; i < arguments.Length; i++)
            {
                var element = Name(arguments[i], ArgumentInfo(n, i), tupleNames, ref tupleIndex);
                elements.Add(names[i] is { } name ? element + " " + name : element);
            }
            return "(" + string.Join(", ", elements) + ")" + Question(type, n);
        }

        var parts = new List<string>();
        var used = 0;
        foreach (var level in DocIds.Nesting(type.IsGenericType ? type.GetGenericTypeDefinition() : type))
        {
            var own = level.GetGenericArguments().Length - used;
            var part = DocIds.StripArity(level.Name);
            if (own > 0)
            {
                var list = new List<string>();
                for (var i = used; i < used + own; i++) list.Add(Name(arguments[i], ArgumentInfo(n, i), tupleNames, ref tupleIndex));
                part += "<" + string.Join(", ", list) + ">";
                used += own;
            }
            parts.Add(part);
        }
        return string.Join(".", parts) + Question(type, n);
    }

    private static NullabilityInfo? ArgumentInfo(NullabilityInfo? n, int i) =>
        n != null && i < n.GenericTypeArguments.Length ? n.GenericTypeArguments[i] : null;

    private static string Question(Type type, NullabilityInfo? n) =>
        !type.IsValueType && n != null && (n.ReadState == NullabilityState.Nullable || n.WriteState == NullabilityState.Nullable) ? "?" : "";

    private string Name(ParameterInfo parameter)
    {
        NullabilityInfo? n = null;
        try { n = _nullability.Create(parameter); } catch (Exception) { }
        return Name(parameter.ParameterType, n, TupleNames(parameter.GetCustomAttribute<TupleElementNamesAttribute>()));
    }

    private static IList<string?>? TupleNames(TupleElementNamesAttribute? attribute) => attribute?.TransformNames;

    // ---- declarations ----

    public static bool IsStatic(Type type) => type.IsClass && type.IsAbstract && type.IsSealed;

    public string TypeDeclaration(Type type, TypeKind kind, IReadOnlyList<Type> baseList)
    {
        var sb = new StringBuilder("public ");
        switch (kind)
        {
            case TypeKind.Delegate:
            {
                var invoke = type.GetMethod("Invoke")!;
                sb.Append("delegate ").Append(ReturnName(invoke)).Append(' ').Append(DeclaredName(type))
                  .Append('(').Append(Parameters(invoke)).Append(");");
                return sb.Append(Constraints(type.GetGenericArguments(), type)).ToString();
            }
            case TypeKind.Enum:
            {
                sb.Append("enum ").Append(type.Name);
                var underlying = Enum.GetUnderlyingType(type);
                if (underlying != typeof(int)) sb.Append(" : ").Append(Name(underlying));
                return sb.ToString();
            }
            case TypeKind.Union:
            {
                var cases = UnionCases(type).Select(c => Name(c.GetParameters()[0]));
                return sb.Append("union ").Append(DeclaredName(type)).Append('(').Append(string.Join(", ", cases)).Append(')').ToString();
            }
        }

        if (IsStatic(type)) sb.Append("static ");
        else if (type.IsClass && type.IsAbstract) sb.Append("abstract ");
        else if (type.IsClass && type.IsSealed) sb.Append("sealed ");
        if (type.IsValueType && type.IsDefined(typeof(IsReadOnlyAttribute), false)) sb.Append("readonly ");
        if (type.IsByRefLike) sb.Append("ref ");
        sb.Append(kind switch
        {
            TypeKind.Record => "record ",
            TypeKind.RecordStruct => "record struct ",
            TypeKind.Struct => "struct ",
            TypeKind.Interface => "interface ",
            _ => "class ",
        });
        sb.Append(DeclaredName(type));
        if (baseList.Count > 0) sb.Append(" : ").Append(string.Join(", ", baseList.Select(Name)));
        return sb.Append(Constraints(type.GetGenericArguments(), type)).ToString();
    }

    /// <summary>The constructors the compiler makes for a union's cases, one per case, in the order they are declared.</summary>
    public static IEnumerable<ConstructorInfo> UnionCases(Type type) =>
        type.GetConstructors(BindingFlags.Public | BindingFlags.Instance)
            .Where(c => c.GetParameters().Length == 1)
            .OrderBy(c => c.MetadataToken);

    /// <summary>A type's own name with its type parameters (and their variance): <c>Signal&lt;T&gt;</c>, <c>IFoo&lt;in T&gt;</c>.</summary>
    public static string DeclaredName(Type type)
    {
        var all = type.GetGenericArguments();
        var inherited = type.DeclaringType?.GetGenericArguments().Length ?? 0;
        var own = all.Skip(inherited).ToArray();
        var name = DocIds.StripArity(type.Name);
        if (own.Length == 0) return name;
        return name + "<" + string.Join(", ", own.Select(p =>
        {
            var variance = p.GenericParameterAttributes & GenericParameterAttributes.VarianceMask;
            return (variance == GenericParameterAttributes.Covariant ? "out " : variance == GenericParameterAttributes.Contravariant ? "in " : "") + p.Name;
        })) + ">";
    }

    public string Member(MemberInfo member, bool inInterface) => member switch
    {
        ConstructorInfo c => Modifiers(c, inInterface) + DocIds.StripArity(c.DeclaringType!.Name) + "(" + Parameters(c) + ")",
        MethodInfo m => Method(m, inInterface),
        PropertyInfo p => Property(p, inInterface),
        FieldInfo f => Field(f),
        EventInfo e => Modifiers(e.AddMethod!, inInterface) + "event " + EventType(e) + " " + e.Name,
        _ => member.Name,
    };

    private string Method(MethodInfo method, bool inInterface)
    {
        var modifiers = Modifiers(method, inInterface);
        if (method.Name is "op_Implicit" or "op_Explicit")
            return modifiers + (method.Name == "op_Implicit" ? "implicit" : "explicit") + " operator " + ReturnName(method) + "(" + Parameters(method) + ")";
        var name = Operators.TryGetValue(method.Name, out var op) ? "operator " + op : method.Name;
        if (method.IsGenericMethod) name += "<" + string.Join(", ", method.GetGenericArguments().Select(a => a.Name)) + ">";
        return modifiers + ReturnName(method) + " " + name + "(" + Parameters(method) + ")" +
               (method.IsGenericMethod ? Constraints(method.GetGenericArguments(), null) : "");
    }

    private string Property(PropertyInfo property, bool inInterface)
    {
        var getter = Visible(property.GetMethod) ? property.GetMethod : null;
        var setter = Visible(property.SetMethod) ? property.SetMethod : null;
        var main = getter ?? setter!;
        var sb = new StringBuilder(Modifiers(main, inInterface));
        if (property.IsDefined(typeof(RequiredMemberAttribute), false)) sb.Append("required ");
        NullabilityInfo? n = null;
        try { n = _nullability.Create(property); } catch (Exception) { }
        sb.Append(Name(property.PropertyType, n, TupleNames(property.GetCustomAttribute<TupleElementNamesAttribute>()))).Append(' ');
        var index = property.GetIndexParameters();
        sb.Append(index.Length > 0 ? "this[" + string.Join(", ", index.Select(Parameter)) + "]" : property.Name);
        sb.Append(" { ");
        if (getter != null) sb.Append(Access(getter, main)).Append("get; ");
        if (setter != null)
        {
            var init = setter.ReturnParameter.GetRequiredCustomModifiers().Contains(typeof(IsExternalInit));
            sb.Append(Access(setter, main)).Append(init ? "init; " : "set; ");
        }
        return sb.Append('}').ToString();
    }

    private static string Access(MethodInfo accessor, MethodInfo main) =>
        accessor == main || Accessibility(accessor) == Accessibility(main) ? "" : Accessibility(accessor) + " ";

    private string Field(FieldInfo field)
    {
        var sb = new StringBuilder(field.IsPublic ? "public " : "protected ");
        if (field.IsLiteral) sb.Append("const ");
        else
        {
            if (field.IsStatic) sb.Append("static ");
            if (field.IsInitOnly) sb.Append("readonly ");
        }
        NullabilityInfo? n = null;
        try { n = _nullability.Create(field); } catch (Exception) { }
        sb.Append(Name(field.FieldType, n, TupleNames(field.GetCustomAttribute<TupleElementNamesAttribute>()))).Append(' ').Append(field.Name);
        if (field.IsLiteral) sb.Append(" = ").Append(Literal(field.GetRawConstantValue(), field.FieldType));
        return sb.ToString();
    }

    private string EventType(EventInfo e)
    {
        NullabilityInfo? n = null;
        try { n = _nullability.Create(e); } catch (Exception) { }
        return Name(e.EventHandlerType!, n, null);
    }

    public static bool Visible(MethodBase? method) =>
        method != null && (method.IsPublic || ((method.IsFamily || method.IsFamilyOrAssembly) && !method.DeclaringType!.IsSealed));

    private static string Accessibility(MethodBase method) => method.IsPublic ? "public" : "protected";

    private static string Modifiers(MethodBase method, bool inInterface)
    {
        var sb = new StringBuilder();
        if (!inInterface) sb.Append(Accessibility(method)).Append(' ');
        if (method.IsStatic) sb.Append("static ");
        if (inInterface)
        {
            if (method.IsStatic && method.IsAbstract) sb.Append("abstract ");
            else if (method.IsStatic && method.IsVirtual) sb.Append("virtual ");
            return sb.ToString();
        }
        if (method is MethodInfo info && method.IsVirtual)
        {
            var overrides = info.GetBaseDefinition() != info;
            if (overrides) sb.Append(method.IsFinal ? "sealed override " : "override ");
            else if (method.IsAbstract) sb.Append("abstract ");
            else if (!method.IsFinal) sb.Append("virtual ");
        }
        return sb.ToString();
    }

    private string ReturnName(MethodInfo method)
    {
        var parameter = method.ReturnParameter;
        NullabilityInfo? n = null;
        try { n = _nullability.Create(parameter); } catch (Exception) { }
        var name = Name(method.ReturnType, n, TupleNames(parameter.GetCustomAttribute<TupleElementNamesAttribute>()));
        if (method.ReturnType.IsByRef) name = (parameter.IsDefined(typeof(IsReadOnlyAttribute), false) ? "ref readonly " : "ref ") + name;
        return name;
    }

    public string Parameters(MethodBase method)
    {
        var parameters = method.GetParameters();
        var extension = method.IsStatic && method.IsDefined(typeof(ExtensionAttribute), false);
        return string.Join(", ", parameters.Select((p, i) => (extension && i == 0 ? "this " : "") + Parameter(p)));
    }

    private string Parameter(ParameterInfo parameter)
    {
        var sb = new StringBuilder();
        if (parameter.CustomAttributes.Any(a => a.AttributeType.Name is "ParamArrayAttribute" or "ParamCollectionAttribute")) sb.Append("params ");
        if (parameter.ParameterType.IsByRef)
        {
            if (parameter.IsOut) sb.Append("out ");
            else if (parameter.CustomAttributes.Any(a => a.AttributeType.Name == "RequiresLocationAttribute")) sb.Append("ref readonly ");
            else if (parameter.IsIn) sb.Append("in ");
            else sb.Append("ref ");
        }
        sb.Append(Name(parameter)).Append(' ').Append(parameter.Name);
        if (parameter.HasDefaultValue) sb.Append(" = ").Append(Literal(parameter.RawDefaultValue, parameter.ParameterType));
        return sb.ToString();
    }

    /// <summary>A constant as code: <c>null</c>, <c>"text"</c>, <c>0.5f</c>, <c>Color.Red</c>.</summary>
    public string Literal(object? value, Type type)
    {
        if (type.IsByRef) type = type.GetElementType()!;
        var underlying = Nullable.GetUnderlyingType(type);
        if (value == null || value is DBNull || value == Missing.Value)
            return type.IsValueType && underlying == null ? "default" : "null";
        if (underlying != null) type = underlying;
        if (type.IsEnum)
        {
            var boxed = Enum.ToObject(type, value);
            var name = Enum.GetName(type, boxed);
            if (name != null) return Name(type) + "." + name;
            var text = boxed.ToString()!;
            if (!char.IsDigit(text[0]) && text[0] != '-')
                return string.Join(" | ", text.Split(", ").Select(part => Name(type) + "." + part));
            return "(" + Name(type) + ")" + Convert.ToString(value, CultureInfo.InvariantCulture);
        }
        return value switch
        {
            string s => "\"" + s.Replace("\\", "\\\\").Replace("\"", "\\\"").Replace("\n", "\\n").Replace("\r", "\\r").Replace("\t", "\\t") + "\"",
            char c => "'" + (c == '\'' ? "\\'" : c == '\\' ? "\\\\" : c.ToString()) + "'",
            bool b => b ? "true" : "false",
            float f => float.IsPositiveInfinity(f) ? "float.PositiveInfinity" : float.IsNegativeInfinity(f) ? "float.NegativeInfinity"
                       : float.IsNaN(f) ? "float.NaN" : f.ToString("R", CultureInfo.InvariantCulture) + "f",
            double d => double.IsPositiveInfinity(d) ? "double.PositiveInfinity" : double.IsNegativeInfinity(d) ? "double.NegativeInfinity"
                       : double.IsNaN(d) ? "double.NaN" : d.ToString("R", CultureInfo.InvariantCulture),
            decimal m => m.ToString(CultureInfo.InvariantCulture) + "m",
            IFormattable f => f.ToString(null, CultureInfo.InvariantCulture),
            _ => value.ToString() ?? "",
        };
    }

    private string Constraints(Type[] parameters, Type? owner)
    {
        // a nested type repeats its outer type's parameters: only its own get constraints here
        var inherited = owner?.DeclaringType?.GetGenericArguments().Length ?? 0;
        var sb = new StringBuilder();
        foreach (var p in parameters.Skip(owner != null ? inherited : 0))
        {
            var list = new List<string>();
            var attributes = p.GenericParameterAttributes;
            var isStruct = (attributes & GenericParameterAttributes.NotNullableValueTypeConstraint) != 0;
            if (isStruct) list.Add(p.IsDefined(typeof(IsUnmanagedAttribute), false) ? "unmanaged" : "struct");
            else if ((attributes & GenericParameterAttributes.ReferenceTypeConstraint) != 0) list.Add("class");
            foreach (var c in p.GetGenericParameterConstraints().Where(c => c != typeof(ValueType)).Select(c => Name(c)).Order(StringComparer.Ordinal))
                list.Add(c);
            if (!isStruct && (attributes & GenericParameterAttributes.DefaultConstructorConstraint) != 0) list.Add("new()");
            if ((attributes & GenericParameterAttributes.AllowByRefLike) != 0) list.Add("allows ref struct");
            if (list.Count > 0) sb.Append(" where ").Append(p.Name).Append(" : ").Append(string.Join(", ", list));
        }
        return sb.ToString();
    }
}

internal enum TypeKind { Class, Record, Struct, RecordStruct, Union, Enum, Interface, Delegate }

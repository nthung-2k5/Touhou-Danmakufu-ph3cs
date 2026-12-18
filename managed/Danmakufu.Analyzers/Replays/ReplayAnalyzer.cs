using System.Collections.Immutable;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.Diagnostics;
using Microsoft.CodeAnalysis.Operations;

namespace Danmakufu.Analyzers.Replays;

/// <summary>
/// Code that a replay cannot repeat: random numbers other than the stage's (DMK2006), the clock (DMK2007) and other threads
/// (DMK2008). A replay holds the keys pressed and the seed of the stage's generator; everything else has to come out the same by
/// itself.
/// </summary>
[DiagnosticAnalyzer(LanguageNames.CSharp)]
public sealed class ReplayAnalyzer : DiagnosticAnalyzer
{
    public override ImmutableArray<DiagnosticDescriptor> SupportedDiagnostics { get; } = ImmutableArray.Create(
        Diagnostics.NonReplayRandom, Diagnostics.WallClock, Diagnostics.OtherThread);

    public override void Initialize(AnalysisContext context)
    {
        context.ConfigureGeneratedCodeAnalysis(GeneratedCodeAnalysisFlags.None);
        context.EnableConcurrentExecution();
        context.RegisterOperationAction(AnalyzeCreation, OperationKind.ObjectCreation);
        context.RegisterOperationAction(AnalyzeInvocation, OperationKind.Invocation);
        context.RegisterOperationAction(AnalyzePropertyReference, OperationKind.PropertyReference);
    }

    private static void AnalyzeCreation(OperationAnalysisContext context)
    {
        if (((IObjectCreationOperation)context.Operation).Type is not INamedTypeSymbol type) return;
        DiagnosticDescriptor? rule = FullName(type) switch
        {
            "System.Random" => Diagnostics.NonReplayRandom,
            "System.Diagnostics.Stopwatch" => Diagnostics.WallClock,
            "System.Threading.Thread" or "System.Threading.Timer" or "System.Timers.Timer" => Diagnostics.OtherThread,
            _ => null,
        };
        if (rule is not null) Report(context, rule, "new " + type.Name);
    }

    private static void AnalyzeInvocation(OperationAnalysisContext context)
    {
        IMethodSymbol method = ((IInvocationOperation)context.Operation).TargetMethod;
        string type = FullName(method.ContainingType);
        DiagnosticDescriptor? rule = (type, method.Name) switch
        {
            ("System.Guid", "NewGuid") => Diagnostics.NonReplayRandom,
            ("System.Security.Cryptography.RandomNumberGenerator", _) when method.IsStatic => Diagnostics.NonReplayRandom,
            ("System.Diagnostics.Stopwatch", "StartNew" or "GetTimestamp" or "GetElapsedTime") => Diagnostics.WallClock,
            ("System.Threading.Tasks.Task", "Run") => Diagnostics.OtherThread,
            ("System.Threading.Tasks.TaskFactory", "StartNew") => Diagnostics.OtherThread,
            ("System.Threading.Tasks.TaskFactory`1", "StartNew") => Diagnostics.OtherThread,
            ("System.Threading.Tasks.Parallel", _) => Diagnostics.OtherThread,
            ("System.Threading.ThreadPool", "QueueUserWorkItem" or "UnsafeQueueUserWorkItem" or "RegisterWaitForSingleObject"
                or "UnsafeRegisterWaitForSingleObject") => Diagnostics.OtherThread,
            _ => null,
        };
        if (rule is not null) Report(context, rule, method.ContainingType.Name + "." + method.Name);
    }

    private static void AnalyzePropertyReference(OperationAnalysisContext context)
    {
        IPropertySymbol property = ((IPropertyReferenceOperation)context.Operation).Property;
        if (!property.IsStatic) return;
        DiagnosticDescriptor? rule = (FullName(property.ContainingType), property.Name) switch
        {
            ("System.Random", "Shared") => Diagnostics.NonReplayRandom,
            ("System.DateTime", "Now" or "UtcNow" or "Today") => Diagnostics.WallClock,
            ("System.DateTimeOffset", "Now" or "UtcNow") => Diagnostics.WallClock,
            ("System.Environment", "TickCount" or "TickCount64") => Diagnostics.WallClock,
            ("System.TimeProvider", "System") => Diagnostics.WallClock,
            _ => null,
        };
        if (rule is not null) Report(context, rule, property.ContainingType.Name + "." + property.Name);
    }

    private static void Report(OperationAnalysisContext context, DiagnosticDescriptor rule, string what) =>
        context.ReportDiagnostic(Diagnostic.Create(rule, context.Operation.Syntax.GetLocation(), what));

    // The metadata name with its namespace: "System.Threading.Tasks.TaskFactory`1"
    private static string FullName(INamedTypeSymbol type)
    {
        string ns = type.ContainingNamespace is { IsGlobalNamespace: false } n ? n.ToDisplayString() + "." : "";
        return ns + type.MetadataName;
    }
}

using System.Collections.Immutable;
using System.Linq;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Diagnostics;
using Microsoft.CodeAnalysis.Operations;

namespace Danmakufu.Analyzers.Tasks;

/// <summary>
/// Frame tasks that cannot work: a loop that never waits (DMK2001), a .NET awaitable inside a DanmakuTask (DMK2002), a frame wait
/// inside an async method that is not a DanmakuTask (DMK2003), an async method that is not a DanmakuTask at all (DMK2004), and a
/// routine that is called and thrown away (DMK2005).
/// </summary>
[DiagnosticAnalyzer(LanguageNames.CSharp)]
public sealed class TaskAnalyzer : DiagnosticAnalyzer
{
    public override ImmutableArray<DiagnosticDescriptor> SupportedDiagnostics { get; } = ImmutableArray.Create(
        Diagnostics.LoopNeverWaits, Diagnostics.ForeignAwaitInTask, Diagnostics.FrameWaitOutsideTask,
        Diagnostics.AsyncNotDanmakuTask, Diagnostics.RoutineDiscarded);

    public override void Initialize(AnalysisContext context)
    {
        context.ConfigureGeneratedCodeAnalysis(GeneratedCodeAnalysisFlags.None);
        context.EnableConcurrentExecution();

        context.RegisterSyntaxNodeAction(AnalyzeLoop, SyntaxKind.WhileStatement, SyntaxKind.DoStatement, SyntaxKind.ForStatement);

        context.RegisterCompilationStartAction(start =>
        {
            if (TaskTypes.From(start.Compilation) is not { } types) return;

            start.RegisterSyntaxNodeAction(c => AnalyzeAwait(c, types), SyntaxKind.AwaitExpression);
            start.RegisterSyntaxNodeAction(c => AnalyzeAsyncFunction(c, types),
                SyntaxKind.MethodDeclaration, SyntaxKind.LocalFunctionStatement, SyntaxKind.ParenthesizedLambdaExpression,
                SyntaxKind.SimpleLambdaExpression, SyntaxKind.AnonymousMethodExpression);
            start.RegisterOperationAction(c => AnalyzeStatement(c, types), OperationKind.ExpressionStatement);
        });
    }

    // ---- DMK2001: while (true) / for (;;) / do ... while (true) with no wait and no way out

    private static void AnalyzeLoop(SyntaxNodeAnalysisContext context)
    {
        (ExpressionSyntax? condition, StatementSyntax body, SyntaxToken keyword) = context.Node switch
        {
            WhileStatementSyntax w => (w.Condition, w.Statement, w.WhileKeyword),
            DoStatementSyntax d => (d.Condition, d.Statement, d.DoKeyword),
            ForStatementSyntax f => (f.Condition, f.Statement, f.ForKeyword),
            _ => (null, null!, default),
        };
        if (body is null) return;
        if (condition is not null)
        {
            Optional<object?> value = context.SemanticModel.GetConstantValue(condition, context.CancellationToken);
            if (!value.HasValue || value.Value is not true) return;
        }

        // A for loop's own increment can await too (for (;; await Wait.Frame))
        if (context.Node is ForStatementSyntax forLoop && forLoop.Incrementors.Any(i => ContainsWait(i))) return;

        if (WaitsOrLeaves(context.Node, body)) return;
        context.ReportDiagnostic(Diagnostic.Create(Diagnostics.LoopNeverWaits, keyword.GetLocation()));
    }

    private static bool ContainsWait(SyntaxNode node) =>
        node.DescendantNodesAndSelf(InSameFunction).Any(n => n is AwaitExpressionSyntax);

    // Whether the body waits (await, yield return, await foreach/using) or can leave the loop (break of this loop, return, throw,
    // yield break, goto); code in lambdas and local functions inside it runs elsewhere and does not count
    private static bool WaitsOrLeaves(SyntaxNode loop, StatementSyntax body)
    {
        foreach (SyntaxNode node in body.DescendantNodesAndSelf(InSameFunction))
        {
            switch (node)
            {
                case AwaitExpressionSyntax:
                case YieldStatementSyntax:
                case ReturnStatementSyntax:
                case ThrowStatementSyntax:
                case ThrowExpressionSyntax:
                case GotoStatementSyntax:
                    return true;
                case CommonForEachStatementSyntax { AwaitKeyword.RawKind: not 0 }:
                case UsingStatementSyntax { AwaitKeyword.RawKind: not 0 }:
                case LocalDeclarationStatementSyntax { AwaitKeyword.RawKind: not 0 }:
                    return true;
                case BreakStatementSyntax brk when BreaksOut(brk, loop):
                    return true;
            }
        }
        return false;
    }

    // A break leaves the closest loop or switch statement around it
    private static bool BreaksOut(BreakStatementSyntax brk, SyntaxNode loop)
    {
        for (SyntaxNode? node = brk.Parent; node is not null; node = node.Parent)
        {
            if (node == loop) return true;
            if (node is WhileStatementSyntax or DoStatementSyntax or ForStatementSyntax or CommonForEachStatementSyntax or SwitchStatementSyntax) return false;
        }
        return false;
    }

    private static bool InSameFunction(SyntaxNode node) =>
        node is not (AnonymousFunctionExpressionSyntax or LocalFunctionStatementSyntax);

    // ---- DMK2002 / DMK2003: what an await waits for against what the method is

    private static void AnalyzeAwait(SyntaxNodeAnalysisContext context, TaskTypes types)
    {
        var awaiting = (AwaitExpressionSyntax)context.Node;
        if (EnclosingFunction(context.SemanticModel, awaiting, context.CancellationToken) is not { } function) return;

        AwaitExpressionInfo info = context.SemanticModel.GetAwaitExpressionInfo(awaiting);
        if (info.GetAwaiterMethod?.ReturnType is not { TypeKind: not TypeKind.Error } awaiter) return;
        ITypeSymbol? awaited = context.SemanticModel.GetTypeInfo(awaiting.Expression, context.CancellationToken).Type;
        string awaitedName = awaited?.ToDisplayString(SymbolDisplayFormat.MinimallyQualifiedFormat) ?? "this";

        bool danmakuAwaiter = types.IsDanmakuAwaiter(awaiter);
        if (types.IsDanmakuTask(function.ReturnType))
        {
            if (!danmakuAwaiter)
            {
                context.ReportDiagnostic(Diagnostic.Create(Diagnostics.ForeignAwaitInTask, awaiting.GetLocation(), awaitedName));
            }
        }
        else if (danmakuAwaiter)
        {
            context.ReportDiagnostic(Diagnostic.Create(Diagnostics.FrameWaitOutsideTask, awaiting.GetLocation(), awaitedName,
                function.ReturnType.ToDisplayString(SymbolDisplayFormat.MinimallyQualifiedFormat)));
        }
    }

    /// <summary>The method, local function, lambda or anonymous method <paramref name="node"/> is in (null at the top level).</summary>
    internal static IMethodSymbol? EnclosingFunction(SemanticModel model, SyntaxNode node, System.Threading.CancellationToken ct)
    {
        for (SyntaxNode? n = node.Parent; n is not null; n = n.Parent)
        {
            switch (n)
            {
                case AnonymousFunctionExpressionSyntax lambda:
                    return model.GetSymbolInfo(lambda, ct).Symbol as IMethodSymbol;
                case LocalFunctionStatementSyntax or BaseMethodDeclarationSyntax or AccessorDeclarationSyntax:
                    return model.GetDeclaredSymbol(n, ct) as IMethodSymbol;
                case ArrowExpressionClauseSyntax { Parent: BasePropertyDeclarationSyntax property }:
                    return (model.GetDeclaredSymbol(property, ct) as IPropertySymbol)?.GetMethod;
                case GlobalStatementSyntax or TypeDeclarationSyntax:
                    return null;
            }
        }
        return null;
    }

    // ---- DMK2004: async methods that are not DanmakuTasks

    private static void AnalyzeAsyncFunction(SyntaxNodeAnalysisContext context, TaskTypes types)
    {
        (SyntaxToken asyncKeyword, SyntaxNode? body, string kind) = context.Node switch
        {
            MethodDeclarationSyntax m => (m.Modifiers.FirstOrDefault(t => t.IsKind(SyntaxKind.AsyncKeyword)), (SyntaxNode?)m.Body ?? m.ExpressionBody, "method"),
            LocalFunctionStatementSyntax l => (l.Modifiers.FirstOrDefault(t => t.IsKind(SyntaxKind.AsyncKeyword)), (SyntaxNode?)l.Body ?? l.ExpressionBody, "local function"),
            AnonymousMethodExpressionSyntax a => (a.AsyncKeyword, (SyntaxNode?)a.Body, "anonymous method"),
            AnonymousFunctionExpressionSyntax f => (f.AsyncKeyword, (SyntaxNode?)f.Body, "lambda"),
            _ => (default, null, ""),
        };
        if (!asyncKeyword.IsKind(SyntaxKind.AsyncKeyword) || body is null) return;

        IMethodSymbol? method = context.Node is AnonymousFunctionExpressionSyntax anonymous
            ? context.SemanticModel.GetSymbolInfo(anonymous, context.CancellationToken).Symbol as IMethodSymbol
            : context.SemanticModel.GetDeclaredSymbol(context.Node, context.CancellationToken) as IMethodSymbol;
        if (method is null || method.ReturnType.TypeKind == TypeKind.Error || types.IsDanmakuTask(method.ReturnType)) return;

        // A frame wait inside is DMK2003 already, at the await itself
        foreach (SyntaxNode node in body.DescendantNodesAndSelf(InSameFunction))
        {
            if (node is AwaitExpressionSyntax awaiting
                && context.SemanticModel.GetAwaitExpressionInfo(awaiting).GetAwaiterMethod?.ReturnType is { } awaiter
                && types.IsDanmakuAwaiter(awaiter))
            {
                return;
            }
        }

        context.ReportDiagnostic(Diagnostic.Create(Diagnostics.AsyncNotDanmakuTask, asyncKeyword.GetLocation(), kind,
            method.ReturnType.ToDisplayString(SymbolDisplayFormat.MinimallyQualifiedFormat)));
    }

    // ---- DMK2005: Volley(12); / _ = Volley(12);

    private static void AnalyzeStatement(OperationAnalysisContext context, TaskTypes types)
    {
        IOperation value = ((IExpressionStatementOperation)context.Operation).Operation;
        if (value is ISimpleAssignmentOperation { Target: IDiscardOperation } discard) value = discard.Value;
        if (value is IConditionalAccessOperation conditional) value = conditional.WhenNotNull;
        while (value is IConversionOperation { IsImplicit: true } conversion) value = conversion.Operand;
        if (value is not IInvocationOperation invocation) return;

        ITypeSymbol? type = invocation.Type;
        string? what = types.IsDanmakuTask(type) ? "DanmakuTask" : types.IsRoutine(type) ? "routine (IEnumerable<Yield>)" : null;
        if (what is null) return;

        context.ReportDiagnostic(Diagnostic.Create(Diagnostics.RoutineDiscarded, context.Operation.Syntax.GetLocation(),
            invocation.TargetMethod.Name, what));
    }
}

/// <summary>The task types of Danmakufu.Host, found once per compilation.</summary>
internal sealed class TaskTypes
{
    private const string HostNamespace = "Danmakufu.Host";

    private readonly INamedTypeSymbol _task;
    private readonly INamedTypeSymbol? _taskOfT;
    private readonly INamedTypeSymbol? _yield;
    private readonly INamedTypeSymbol? _enumerable;

    private TaskTypes(INamedTypeSymbol task, INamedTypeSymbol? taskOfT, INamedTypeSymbol? yield, INamedTypeSymbol? enumerable)
    {
        _task = task;
        _taskOfT = taskOfT;
        _yield = yield;
        _enumerable = enumerable;
    }

    public static TaskTypes? From(Compilation compilation) =>
        compilation.GetTypeByMetadataName(HostNamespace + ".DanmakuTask") is { } task
            ? new TaskTypes(task, compilation.GetTypeByMetadataName(HostNamespace + ".DanmakuTask`1"),
                compilation.GetTypeByMetadataName(HostNamespace + ".Yield"),
                compilation.GetTypeByMetadataName("System.Collections.Generic.IEnumerable`1"))
            : null;

    /// <summary>DanmakuTask, DanmakuTask&lt;T&gt; (or a type derived from them).</summary>
    public bool IsDanmakuTask(ITypeSymbol? type)
    {
        for (ITypeSymbol? t = type; t is not null; t = t.BaseType)
        {
            if (SymbolEqualityComparer.Default.Equals(t, _task)) return true;
            if (_taskOfT is not null && SymbolEqualityComparer.Default.Equals(t.OriginalDefinition, _taskOfT)) return true;
        }
        return false;
    }

    /// <summary>IEnumerable&lt;Yield&gt;, the iterator routine, or a type that is one (a Tween&lt;T&gt;).</summary>
    public bool IsRoutine(ITypeSymbol? type) =>
        type is not null && (IsEnumerableOfYield(type) || type.AllInterfaces.Any(IsEnumerableOfYield));

    private bool IsEnumerableOfYield(ITypeSymbol type) =>
        type is INamedTypeSymbol { IsGenericType: true } named && _enumerable is not null && _yield is not null
        && SymbolEqualityComparer.Default.Equals(named.OriginalDefinition, _enumerable)
        && SymbolEqualityComparer.Default.Equals(named.TypeArguments[0], _yield);

    /// <summary>The awaiters of frame waits, routines, signals and DanmakuTasks: all of them are Danmakufu.Host's own.</summary>
    public bool IsDanmakuAwaiter(ITypeSymbol awaiter) =>
        awaiter.ContainingNamespace?.ToDisplayString() == HostNamespace;
}

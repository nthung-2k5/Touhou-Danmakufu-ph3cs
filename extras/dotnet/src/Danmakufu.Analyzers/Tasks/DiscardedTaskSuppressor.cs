using System.Collections.Immutable;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Diagnostics;

namespace Danmakufu.Analyzers.Tasks;

/// <summary>
/// Hides the compiler's CS4014 ("not awaited, so it carries on without waiting") for a DanmakuTask: a DanmakuTask is cold, it does
/// not carry on at all, and DMK2005 says so at the same place.
/// </summary>
[DiagnosticAnalyzer(Microsoft.CodeAnalysis.LanguageNames.CSharp)]
public sealed class DiscardedTaskSuppressor : DiagnosticSuppressor
{
    internal static readonly SuppressionDescriptor Rule = new(
        "DMKSP4014", "CS4014",
        "A DanmakuTask that is not awaited does not run at all: DMK2005 reports it");

    public override ImmutableArray<SuppressionDescriptor> SupportedSuppressions { get; } = ImmutableArray.Create(Rule);

    public override void ReportSuppressions(SuppressionAnalysisContext context)
    {
        if (TaskTypes.From(context.Compilation) is not { } types) return;

        foreach (Diagnostic diagnostic in context.ReportedDiagnostics)
        {
            SyntaxTree? tree = diagnostic.Location.SourceTree;
            if (tree is null) continue;
            SyntaxNode node = tree.GetRoot(context.CancellationToken).FindNode(diagnostic.Location.SourceSpan, getInnermostNodeForTie: true);
            if (node is ExpressionStatementSyntax statement) node = statement.Expression;
            if (node is not ExpressionSyntax expression) continue;

            ITypeSymbol? type = context.GetSemanticModel(tree).GetTypeInfo(expression, context.CancellationToken).Type;
            if (types.IsDanmakuTask(type)) context.ReportSuppression(Suppression.Create(Rule, diagnostic));
        }
    }
}

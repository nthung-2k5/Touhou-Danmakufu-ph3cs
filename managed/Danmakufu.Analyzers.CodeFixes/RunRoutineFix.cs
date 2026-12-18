using System.Collections.Immutable;
using System.Composition;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using Danmakufu.Analyzers.Tasks;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CodeActions;
using Microsoft.CodeAnalysis.CodeFixes;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Formatting;

namespace Danmakufu.Analyzers.CodeFixes;

/// <summary>
/// DMK2005 on <c>Volley(12);</c>: runs the routine, whichever ways fit where it is: as a task of its own (<c>AddTask(Volley(12));</c>,
/// where the script's AddTask is in reach), as part of this one (<c>await Volley(12);</c> in a DanmakuTask, <c>yield return
/// Volley(12);</c> in an iterator routine).
/// </summary>
[ExportCodeFixProvider(LanguageNames.CSharp, Name = nameof(RunRoutineFix)), Shared]
public sealed class RunRoutineFix : CodeFixProvider
{
    public override ImmutableArray<string> FixableDiagnosticIds { get; } = ImmutableArray.Create(Diagnostics.RoutineDiscarded.Id);

    // Several fixes per diagnostic: fixing all of them at once would have to pick one, so there is no fix-all
    public override FixAllProvider? GetFixAllProvider() => null;

    public override async Task RegisterCodeFixesAsync(CodeFixContext context)
    {
        SyntaxNode? root = await context.Document.GetSyntaxRootAsync(context.CancellationToken).ConfigureAwait(false);
        SemanticModel? model = await context.Document.GetSemanticModelAsync(context.CancellationToken).ConfigureAwait(false);
        if (root is null || model is null || TaskTypes.From(model.Compilation) is not { } types) return;

        foreach (Diagnostic diagnostic in context.Diagnostics)
        {
            if (root.FindNode(diagnostic.Location.SourceSpan) is not ExpressionStatementSyntax statement) continue;

            // `_ = Volley(12);` runs `Volley(12)`
            ExpressionSyntax call = statement.Expression is AssignmentExpressionSyntax { Left: IdentifierNameSyntax { Identifier.ValueText: "_" } } discard
                ? discard.Right
                : statement.Expression;
            call = call.WithoutTrivia();

            if (model.LookupSymbols(statement.SpanStart, name: "AddTask").Any(s => s is IMethodSymbol))
            {
                Register(context, diagnostic, statement, "Run it as a task of its own (AddTask)", nameof(RunRoutineFix) + ".AddTask",
                    SyntaxFactory.ExpressionStatement(SyntaxFactory.InvocationExpression(SyntaxFactory.IdentifierName("AddTask"),
                        SyntaxFactory.ArgumentList(SyntaxFactory.SingletonSeparatedList(SyntaxFactory.Argument(call))))));
            }

            IMethodSymbol? function = TaskAnalyzer.EnclosingFunction(model, statement, context.CancellationToken);
            if (function is { IsAsync: true } && types.IsDanmakuTask(function.ReturnType))
            {
                Register(context, diagnostic, statement, "Await it (part of this task)", nameof(RunRoutineFix) + ".Await",
                    SyntaxFactory.ExpressionStatement(SyntaxFactory.AwaitExpression(call)));
            }
            else if (function is { IsAsync: false } && types.IsRoutine(function.ReturnType) && IsIterator(statement))
            {
                Register(context, diagnostic, statement, "Yield it (part of this routine)", nameof(RunRoutineFix) + ".Yield",
                    SyntaxFactory.YieldStatement(SyntaxKind.YieldReturnStatement, call));
            }
        }
    }

    // The function the statement is in has a yield statement of its own
    private static bool IsIterator(SyntaxNode node)
    {
        SyntaxNode? body = node.Ancestors().FirstOrDefault(n => n is AnonymousFunctionExpressionSyntax or LocalFunctionStatementSyntax
            or BaseMethodDeclarationSyntax or AccessorDeclarationSyntax);
        return body is not null && body.DescendantNodes(n => n is not (AnonymousFunctionExpressionSyntax or LocalFunctionStatementSyntax) || n == body)
            .OfType<YieldStatementSyntax>().Any();
    }

    private static void Register(CodeFixContext context, Diagnostic diagnostic, StatementSyntax old, string title, string key, StatementSyntax replacement) =>
        context.RegisterCodeFix(CodeAction.Create(title, ct => ReplaceAsync(context.Document, old, replacement, ct), equivalenceKey: key), diagnostic);

    private static async Task<Document> ReplaceAsync(Document document, StatementSyntax old, StatementSyntax replacement, CancellationToken ct)
    {
        SyntaxNode? root = await document.GetSyntaxRootAsync(ct).ConfigureAwait(false);
        if (root is null) return document;
        return document.WithSyntaxRoot(root.ReplaceNode(old, replacement.WithTriviaFrom(old).WithAdditionalAnnotations(Formatter.Annotation)));
    }
}

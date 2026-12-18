using System;
using System.Collections.Immutable;
using System.Composition;
using System.Globalization;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CodeActions;
using Microsoft.CodeAnalysis.CodeFixes;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Formatting;
using Microsoft.CodeAnalysis.Simplification;

namespace Danmakufu.Analyzers.CodeFixes;

/// <summary>DMK2002 on <c>await Task.Delay(1000)</c>: <c>await Wait.Frames(60)</c>, the same time at 60 frames a second.</summary>
[ExportCodeFixProvider(LanguageNames.CSharp, Name = nameof(WaitFramesFix)), Shared]
public sealed class WaitFramesFix : CodeFixProvider
{
    /// <summary>The frames a second the engine runs scripts at.</summary>
    internal const int FramesPerSecond = 60;

    public override ImmutableArray<string> FixableDiagnosticIds { get; } = ImmutableArray.Create(Diagnostics.ForeignAwaitInTask.Id);

    public override FixAllProvider GetFixAllProvider() => WellKnownFixAllProviders.BatchFixer;

    public override async Task RegisterCodeFixesAsync(CodeFixContext context)
    {
        SyntaxNode? root = await context.Document.GetSyntaxRootAsync(context.CancellationToken).ConfigureAwait(false);
        SemanticModel? model = await context.Document.GetSemanticModelAsync(context.CancellationToken).ConfigureAwait(false);
        if (root is null || model is null) return;

        foreach (Diagnostic diagnostic in context.Diagnostics)
        {
            if (root.FindNode(diagnostic.Location.SourceSpan, getInnermostNodeForTie: true) is not AwaitExpressionSyntax awaiting) continue;
            if (awaiting.Expression is not InvocationExpressionSyntax { ArgumentList.Arguments.Count: 1 } call) continue;
            ArgumentSyntax argument = call.ArgumentList.Arguments[0];
            if (model.GetSymbolInfo(call, context.CancellationToken).Symbol is not IMethodSymbol
                {
                    Name: "Delay", ContainingType: { Name: "Task", ContainingNamespace: var ns },
                } method || ns.ToDisplayString() != "System.Threading.Tasks" || method.Parameters[0].Type.SpecialType != SpecialType.System_Int32)
            {
                continue;
            }
            if (model.GetConstantValue(argument.Expression, context.CancellationToken) is not { HasValue: true, Value: int milliseconds }) continue;

            int frames = Math.Max(1, (int)Math.Round(milliseconds * FramesPerSecond / 1000.0, MidpointRounding.AwayFromZero));
            string title = "Wait " + frames.ToString(CultureInfo.InvariantCulture) + (frames == 1 ? " frame" : " frames")
                + " (" + milliseconds.ToString(CultureInfo.InvariantCulture) + " ms at " + FramesPerSecond + " frames a second)";
            context.RegisterCodeFix(
                CodeAction.Create(title, ct => ReplaceAsync(context.Document, call, frames, ct), equivalenceKey: nameof(WaitFramesFix)),
                diagnostic);
        }
    }

    private static async Task<Document> ReplaceAsync(Document document, InvocationExpressionSyntax call, int frames, CancellationToken ct)
    {
        SyntaxNode? root = await document.GetSyntaxRootAsync(ct).ConfigureAwait(false);
        if (root is null) return document;
        // Wait.Frames(n), with Wait written in full and shortened to what the file's usings allow
        ExpressionSyntax waitType = SyntaxFactory.ParseExpression("global::Danmakufu.Host.Wait").WithAdditionalAnnotations(Simplifier.Annotation);
        ExpressionSyntax wait = SyntaxFactory.InvocationExpression(
                SyntaxFactory.MemberAccessExpression(SyntaxKind.SimpleMemberAccessExpression, waitType, SyntaxFactory.IdentifierName("Frames")),
                SyntaxFactory.ArgumentList(SyntaxFactory.SingletonSeparatedList(SyntaxFactory.Argument(
                    SyntaxFactory.LiteralExpression(SyntaxKind.NumericLiteralExpression, SyntaxFactory.Literal(frames))))))
            .WithAdditionalAnnotations(Formatter.Annotation)
            .WithTriviaFrom(call);
        return document.WithSyntaxRoot(root.ReplaceNode(call, wait));
    }
}

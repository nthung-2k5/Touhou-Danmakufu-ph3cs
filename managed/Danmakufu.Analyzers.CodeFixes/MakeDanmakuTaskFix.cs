using System.Collections.Immutable;
using System.Composition;
using System.Linq;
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

/// <summary>
/// DMK2003 / DMK2004: makes the async method (or local function) a DanmakuTask: <c>void</c>, <c>Task</c> and <c>ValueTask</c>
/// become <c>DanmakuTask</c>, <c>Task&lt;T&gt;</c> and <c>ValueTask&lt;T&gt;</c> become <c>DanmakuTask&lt;T&gt;</c>. A lambda's type
/// comes from where it is passed, so it gets no fix.
/// </summary>
[ExportCodeFixProvider(LanguageNames.CSharp, Name = nameof(MakeDanmakuTaskFix)), Shared]
public sealed class MakeDanmakuTaskFix : CodeFixProvider
{
    public override ImmutableArray<string> FixableDiagnosticIds { get; } =
        ImmutableArray.Create(Diagnostics.FrameWaitOutsideTask.Id, Diagnostics.AsyncNotDanmakuTask.Id);

    public override FixAllProvider GetFixAllProvider() => WellKnownFixAllProviders.BatchFixer;

    public override async Task RegisterCodeFixesAsync(CodeFixContext context)
    {
        SyntaxNode? root = await context.Document.GetSyntaxRootAsync(context.CancellationToken).ConfigureAwait(false);
        if (root is null) return;

        foreach (Diagnostic diagnostic in context.Diagnostics)
        {
            SyntaxNode node = root.FindToken(diagnostic.Location.SourceSpan.Start).Parent!;
            SyntaxNode? function = node.AncestorsAndSelf().FirstOrDefault(n => n is AnonymousFunctionExpressionSyntax or LocalFunctionStatementSyntax or MethodDeclarationSyntax);
            if (function is not (LocalFunctionStatementSyntax or MethodDeclarationSyntax)) continue;

            TypeSyntax returnType = function is MethodDeclarationSyntax m ? m.ReturnType : ((LocalFunctionStatementSyntax)function).ReturnType;
            TypeSyntax? replacement = DanmakuTaskFor(returnType);
            if (replacement is null) continue;

            string title = "Make it a " + (replacement is QualifiedNameSyntax { Right: GenericNameSyntax } ? "DanmakuTask<T>" : "DanmakuTask");
            context.RegisterCodeFix(
                CodeAction.Create(title, ct => ReplaceAsync(context.Document, returnType, replacement, ct), equivalenceKey: nameof(MakeDanmakuTaskFix)),
                diagnostic);
        }
    }

    // void / Task / ValueTask -> DanmakuTask, Task<T> / ValueTask<T> -> DanmakuTask<T>; anything else: no fix
    private static TypeSyntax? DanmakuTaskFor(TypeSyntax returnType)
    {
        if (returnType is PredefinedTypeSyntax predefined && predefined.Keyword.IsKind(SyntaxKind.VoidKeyword)) return Host("DanmakuTask");

        SimpleNameSyntax? name = returnType switch
        {
            SimpleNameSyntax simple => simple,
            QualifiedNameSyntax qualified => qualified.Right,
            AliasQualifiedNameSyntax alias => alias.Name,
            _ => null,
        };
        if (name is null || name.Identifier.ValueText is not ("Task" or "ValueTask")) return null;

        return name is GenericNameSyntax { TypeArgumentList.Arguments.Count: 1 } generic
            ? Host("DanmakuTask" + generic.TypeArgumentList.ToString())
            : Host("DanmakuTask");
    }

    // global::Danmakufu.Host.<type>, shortened to what the file's usings allow
    private static TypeSyntax Host(string type) =>
        SyntaxFactory.ParseTypeName("global::Danmakufu.Host." + type).WithAdditionalAnnotations(Simplifier.Annotation, Formatter.Annotation);

    private static async Task<Document> ReplaceAsync(Document document, TypeSyntax old, TypeSyntax replacement, CancellationToken ct)
    {
        SyntaxNode? root = await document.GetSyntaxRootAsync(ct).ConfigureAwait(false);
        if (root is null) return document;
        replacement = replacement.WithTriviaFrom(old);
        return document.WithSyntaxRoot(root.ReplaceNode(old, replacement));
    }
}

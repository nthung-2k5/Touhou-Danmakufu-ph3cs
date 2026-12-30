---
id: DOC-083
title: "Write and check documentation"
type: how-to
track: none
audience: engine-contributor
build_scope: tooling
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [add-engine-function.md, change-csharp-api.md]
---

<!-- page: DOC-083 -->
# Write and check documentation

> **Tooling only.** These are the tools behind this site. Nothing of them is shipped with a game.

**Goal:** a new or changed page that readers find, and whose links and examples work.

**You need** Python 3; the .NET 11 SDK if you change comments of the C# API.

## Pick the page type

Every page does one of four things. Do not mix them; link instead.

```mermaid
graph TD
  Q1{"Does the reader want<br/>to do something now?"}
  Q1 -- yes --> Q2{"Is this their first time?"}
  Q1 -- "no, to know something" --> Q3{"Do they look up a fact?"}
  Q2 -- yes --> T["Tutorial<br/>one path that works"]
  Q2 -- no --> H["How-to guide<br/>steps to a goal: guides/"]
  Q3 -- yes --> R["Reference<br/>tables: reference/"]
  Q3 -- "no, they ask why" --> E["Explanation<br/>prose: concepts/, contributing/"]
```

- Write short, plain sentences. Many readers do not have English as their first language.
- Give the C# example first, then the Luau one.
- What must not be missed goes into a quote block with bold words at its start: `> **Never edit ...**`.
- A page that is not about finished games says so directly below its title.

Each page begins with a header (id, title, type, audience, prerequisites). Copy it from a page of the same kind.

## Preview the site

Once:

```powershell
python -m venv build/docs-venv
```

```powershell
build/docs-venv/Scripts/python -m pip install -r docs/requirements.txt
```

Then, each time:

```powershell
build/docs-venv/Scripts/zensical serve
```

Open <http://localhost:8137>. The page follows every save.

> **Every page must also read well on GitHub.** So write plain Markdown only: no admonitions, no tabs, no HTML. Diagrams are `mermaid` or `text` blocks, which both can
> show.

Inside a list, indent a second paragraph or a code block by four spaces, with an empty line before it. GitHub accepts less, the site does not.

## Add a page to the navigation

Add a line to `nav` in `mkdocs.yml`, under the fitting heading:

```yaml
nav:
  - Guides:
      - Fire bullets and patterns: guides/fire-bullets.md
```

A page that is not in `nav` is still built, but nobody finds it. The pages in `csharp/api/` and `luau/api/` need no line.

If you move or rename a page or a heading, keep the old place alive: leave a page with links, or correct every link to it.

## Write snippets that can be checked

- **Say the language** after the fence: `csharp`, `lua`, `glsl`, `toml`, `powershell`, `text`.
- **Write code that compiles.** Copy it into a script and build it. For Luau, the type checker does it: [LuauTypesCheck](tools.md#luautypescheck).
- Something that is not complete, or not real code, belongs into a `text` block.
- One command per `powershell` block, so that it can be copied.

**No automatic check compiles the examples yet.** Whoever changes an API has to look for its name in `docs/`.

## Update the generated references

Never edit the pages in `csharp/api/` and `luau/api/`. They are made from comments:

| Pages | Made from | Command |
| --- | --- | --- |
| `csharp/api/` | the comments in `extras/dotnet/src/Danmakufu.Host` | `dotnet run --project extras/dotnet/src/Danmakufu.ApiReference` |
| `luau/api/` | the `---` comments in `data/game/types/std` and `data/game/types/engine.d.luau` | `python -I tools/gen_bindings.py` |

In C# comments, `<example><code>` becomes a code block. Tests fail if you forget to run these.

## Run the strict link check

```powershell
build/docs-venv/Scripts/zensical build --clean --strict
```

It fails for a link to a page or a heading that is not there.

> **It does not notice links that leave `docs/scripting`**, such as those to source files. Use full addresses on GitHub for these, and try them.

---
id: DOC-074
title: "How assets are loaded and cached"
type: explanation
track: none
audience: engine-contributor
build_scope: developer
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [architecture.md]
related: [../guides/preload-files.md]
---

<!-- page: DOC-074 -->
# How assets are loaded and cached

> **Developer scope.** This explains the engine's asset managers. For loading from a script, see [Load files without stalling](../guides/preload-files.md).

Textures, shaders, models and sounds each have a manager. All four are instances of one template, `AssetManager<T>`, and `AssetRegistry` owns them. What follows is
true for each.

## Weak cache, strong callers

A manager remembers what it has loaded, by name. But it holds only *weak* references: it can find an asset, and does not keep it alive. The sprites that show a
texture keep it. When the last one goes, so does the texture, and the entry is removed.

The other way round, with a cache that owns its assets, every user would have to say when it is done. One that forgets fills the memory. With weak references nobody
can forget. The price is that an asset may go too early: a sprite is deleted, and the next one a second later loads the same file again. So
something else [pins](#what-pins-a-preloaded-file) what scripts use.

## Decode on a worker, finish on the main thread

Loading has two halves:

1. **Decode:** unpack the picture, read the model, compile nothing yet. This takes long and needs only the processor.
2. **Finish:** hand the result to OpenGL or the mixer. This is short.

```mermaid
sequenceDiagram
  participant S as Script (main thread)
  participant M as AssetManager
  participant W as Worker
  S->>M: preload "boss.png"
  M->>M: read the file, note the name as "in flight"
  M->>W: decode
  M-->>S: asset, state Loading
  Note over S: the stage goes on
  W->>W: unpack the picture
  W->>M: put into the queue
  Note over M: next frame, update()
  M->>M: finish: upload to the GPU
  M-->>S: state Ready
```

> **Uploads to the GPU happen on the main thread only.** The OpenGL context belongs to it. A worker must not touch OpenGL, not even by dropping the last reference to
> a texture, which would free it. That is why the loader, not the worker, keeps the asset.

Finishing is limited to about 3 ms a frame for each manager, but at least one asset. Large pictures are uploaded in pieces. Otherwise twenty preloads that end
together would freeze the very frame they were meant to save.

A loader takes part only if its author marked it as safe (`kBackgroundSafe`). The default is no, and the compiler refuses the rest.

## Waiting for a load in flight

What if a script needs a picture *now* that is still being decoded? Loading it a second time would waste the work. So the main thread waits for the worker, then
finishes just this one asset, not everything in the queue.

> **The lock on the cache is never held during a load.** It protects only the look-up and the entry, which take no time. A model asks for its textures while it is
> loaded. If the lock were still held, it would wait for itself. This happened in an earlier version, and is the reason for the rule.

An asset that asks for itself in its own loader is a mistake. The list of names in flight notices it, logs it, and gives back nothing.

## Failures are never cached

A file that is missing or broken gives an asset in the state *Error*, and that does not go into the cache. The next request tries again. During development this is
what you want: you put the missing file in place, start the stage again, and it is there. A game that asks for a missing file every frame pays for it each time, and
sees it in the log.

## What pins a preloaded file

With a weak cache, a preload would be pointless: nobody shows the picture yet, so it would be gone at once. So the script side keeps strong references in tables of
its own:

- every texture that a script preloads or a sprite asks for,
- every model used or preloaded,
- every preloaded sound.

They are released by an explicit unload, or when the script world is cleared, which is when the package ends. **The end of a stage does not release them**, so a
package can load the files of its next stage while the current one runs.

---
id: DOC-062
title: "Use generated asset names in C#"
type: how-to
track: none
audience: gameplay-programmer
build_scope: tooling
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [project-setup.md]
related: [../reference/anim-files.md, ../reference/shot-item-sheets.md, build-checks.md]
---

<!-- page: DOC-062 -->
# Use generated asset names in C#

> **Tooling only.** The classes are written while the project builds. In the game only the paths are left.

Goal: name a picture, a sound, an animation clip or a shot graphic by an identifier the compiler checks, instead of a string that fails when the
engine tries to load it. You need a project made with the `Danmakufu.Sdk`; see [Set up, run and deploy a C# project](project-setup.md).

## Add a file and use its name

1. Put the file under the project's `assets/` folder, for example `assets/sfx/shot.wav`.
2. Build. The file is copied next to the DLL without the `assets/` part, and `Assets` has a member for it.
3. Use the member. It holds the full path.

    ```csharp
    sprite.SetTexture(Assets.Boss_png);
    Sound.PlaySe(Assets.Sfx.Shot_wav);
    ```

| File | Member |
| --- | --- |
| `assets/boss.png` | `Assets.Boss_png` |
| `assets/sfx/shot.wav` | `Assets.Sfx.Shot_wav` |
| `assets/boss (2).png` | `Assets.Boss_2_png` |
| `assets/3way.png` | `Assets._3way_png` |

The names work anywhere: in a player script, a static field, a helper class. **A file that is renamed or removed fails the build where it is used.** Two
files that would get the same name are numbered (`A_b_png`, `A_b_png_2`), with the message [DMK1004](build-checks.md#asset-diagnostics).

## Name animation clips and values

An [`.anim` file](../reference/anim-files.md) gets a class named after it with `Anim` appended. For `assets/Boss.anim`:

```text
texture Boss.png
frame idle  0 0 64 64
frame cast  64 0 128 64
clip  idle  idle
clip  cast  cast
when spell and not moving -> cast
when speed == 0 -> idle
```

```csharp
Boss.Animate(BossAnim.Path);
Boss.Anim.Set(BossAnim.Values.Spell, true);
bool casting = Boss.Anim.IsPlaying(BossAnim.Clips.Cast);
```

`Values` has only the names your script sets. The ones the stage supplies (`speed`, `vx`, `key.left` ...) are left out.

## Name shot graphics

1. Give the blocks of the [sheet](../reference/shot-item-sheets.md) a `name`, a word or a string. The engine skips that key.

    ```text
    #UserShotData
    shot_image = "./MyShots.png"
    ShotData { id = 1  name = Needle     rect = (0, 0, 16, 16) }
    ShotData { id = 2  name = "big ball" rect = (16, 0, 48, 32) }
    ```

2. Load the sheet by its class, and use the names as ids.

    ```csharp
    Shot.LoadEnemyShotData(MyShots.Path);
    Shot.Fire(x, y, MyShots.Needle, Motion.Linear(3, 90));
    Shot.Fire(x, y, MyShots.Big_ball, Motion.Linear(2, 90));
    ```

A sheet without names gets no class. Its path is still in `Assets`.

## Declare files outside assets/

Declare the file as a `DanmakufuAsset` in the project, with the path it has next to the DLL:

```xml
<ItemGroup>
  <DanmakufuAsset Include="../shared/boss.png" AssetPath="img/boss.png" />   <!-- Assets.Img.Boss_png -->
  <None Include="../shared/boss.png" Link="img/boss.png" CopyToOutputDirectory="PreserveNewest" />
</ItemGroup>
```

**Declaring an asset does not copy it.** The second line does. Without `AssetPath` the `Link` counts, and without that the file's name.

## Rename or turn off the class

| To | Write in the project |
| --- | --- |
| rename `Assets` | `<DanmakufuAssetsClass>Files</DanmakufuAssetsClass>` |
| turn it off | `<DanmakufuGenerateAssets>false</DanmakufuGenerateAssets>` |
| rename the class of one `.anim` file or sheet | `<DanmakufuAsset Include="assets/Boss.anim" ClassName="BossPoses" />` |

For a file in a subfolder of `assets/`, add its `AssetPath` (`AssetPath="bosses/Boss.anim"`).

Without the class, build a path from the script's folder: `ScriptDirectory + "boss.png"`. Where there is no script object, such as in a static field, use
`Scheduler.DirectoryOf(typeof(MyAttack).Assembly)`.

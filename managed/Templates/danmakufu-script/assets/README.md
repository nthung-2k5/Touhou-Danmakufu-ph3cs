# assets

Put your script's pictures, sounds, models and data files here. `dotnet build` copies everything under this folder (subfolders
included) next to the built DLL, without the `assets/` part:

    assets/boss.png        ->  bin/Debug/boss.png
    assets/sfx/shot.wav    ->  bin/Debug/sfx/shot.wav

(and to `<engine>/script/MyScript/` the same way, with `dotnet build -t:DanmakufuDeploy`).

Every file here is also a member of the generated `Assets` class, holding its full path (the DLL's folder and the file's path in
it), in a nested class per folder. It works everywhere, a player script and static fields included:

    sprite.SetTexture(Assets.Boss_png);          // assets/boss.png
    Sound.PlaySe(Assets.Sfx.Shot_wav);           // assets/sfx/shot.wav

A sprite animation (`boss.anim`) also gets a class of its clips and values (`BossAnim.Path`, `BossAnim.Clips.Idle`,
`BossAnim.Values.Spell`), and a shot or item sheet whose blocks have a `name = ...` gets the ids of those graphics
(`MyShots.Needle`). A file that is renamed or removed then fails the build where it is used, instead of failing to load in the
engine. More in the engine's docs/scripting/csharp/build-checks.md.

`ScriptDirectory + "boss.png"` still works in a script, a stage or a boss step.

In `[Script(Image = "...")]` a leading `./` means the DLL's folder: `Image = "./preview.png"`.

This README itself is not copied.

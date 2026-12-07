# assets

Put your script's pictures, sounds, models and data files here. `dotnet build` copies everything under this folder (subfolders
included) next to the built DLL, without the `assets/` part:

    assets/boss.png        ->  bin/Debug/boss.png
    assets/sfx/shot.wav    ->  bin/Debug/sfx/shot.wav

(and to `<engine>/script/MyScript/` the same way, with `dotnet build -t:DanmakufuDeploy`).

In a script, a stage or a boss step, build the path from `ScriptDirectory` (the folder of your DLL, ending with `/`; relative to the
engine when the DLL is inside it, absolute otherwise):

    sprite.SetTexture(ScriptDirectory + "boss.png");

A player script has no `ScriptDirectory`: ask for the folder of its assembly instead,

    private static readonly string Dir = Scheduler.DirectoryOf(typeof(MyPlayer).Assembly);

In `[Script(Image = "...")]` a leading `./` means the DLL's folder: `Image = "./preview.png"`.

This README itself is not copied.

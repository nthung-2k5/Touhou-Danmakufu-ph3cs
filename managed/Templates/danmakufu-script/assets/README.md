# assets

Put your script's pictures, sounds, models and data files here. `dotnet build` copies everything under this folder (subfolders
included) next to the built DLL, without the `assets/` part:

    assets/boss.png        ->  <engine>/script/MyScript/boss.png
    assets/sfx/shot.wav    ->  <engine>/script/MyScript/sfx/shot.wav

In a script, a stage or a boss step, build the path from `ScriptDirectory` (the folder of your DLL, relative to the engine, ending
with `/`):

    sprite.SetTexture(ScriptDirectory + "boss.png");

A player script has no `ScriptDirectory`: write the engine-relative path, `script/MyScript/rumia.png`.

In `[Script(Image = "...")]` a leading `./` means the DLL's folder: `Image = "./preview.png"`.

This README itself is not copied.

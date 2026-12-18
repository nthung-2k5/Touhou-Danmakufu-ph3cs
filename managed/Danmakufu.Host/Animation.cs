using static Danmakufu.Host.Native;

namespace Danmakufu.Host;

/// <summary>
/// The values an object's sprite animation rules read (<see cref="StgSpriteObject.Anim"/>): <c>Boss.Anim["concentrate"] = 1;</c> or
/// <c>Boss.Anim.Set("concentrate", true);</c>. Unset values are 0.
/// </summary>
public sealed class AnimationValues
{
    private readonly StgSpriteObject _owner;
    private readonly Dictionary<string, double> _values = [];

    internal AnimationValues(StgSpriteObject owner) => _owner = owner;

    /// <summary>A value by name (0 if never set).</summary>
    public double this[string name]
    {
        get => _values.GetValueOrDefault(name);
        set
        {
            _values[name] = value;
            Stg_Animation_Set(_owner.Handle, name, value);
        }
    }

    /// <summary>Sets a flag: true counts as 1, false as 0.</summary>
    public void Set(string name, bool value) => this[name] = value ? 1 : 0;

    /// <summary>True if the object shows the clip <paramref name="clip"/> now.</summary>
    public bool IsPlaying(string clip) => Stg_Animation_IsPlaying(_owner.Handle, clip) != 0;
}

public abstract partial class StgSpriteObject
{
    private AnimationValues? _anim;

    /// <summary>
    /// Animates the object (an enemy or the player) with a sprite animation file: frames, clips, and the rules that pick
    /// the clip from its movement and from <see cref="Anim"/>. The stage then shows the right frame every frame, by itself. False if the
    /// file is missing or malformed (logged). See "Sprite animations" in docs/scripting/engine.md.
    /// <code>Boss.Animate(ScriptDirectory + "ExRumia.anim");</code>
    /// </summary>
    public bool Animate(string path) => Stg_Animation_Attach(Handle, path) != 0;

    /// <summary>Stops animating the object: it keeps the frame it shows.</summary>
    public void StopAnimating() => Stg_Animation_Detach(Handle);

    /// <summary>The values its animation rules read, by name.</summary>
    public AnimationValues Anim => _anim ??= new AnimationValues(this);
}

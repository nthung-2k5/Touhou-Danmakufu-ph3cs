namespace Danmakufu.Host;

/// <summary>
/// Which frames a slowed stage runs (StartSlow): of every 60, <c>fps</c> of them, spread evenly. The default value is normal speed.
/// The same arithmetic as the engine's stage runner for Luau (script_core/StageRunner.cpp).
/// </summary>
internal struct SlowMotion(int fps)
{
    public const int Normal = 60;

    private readonly int _fps = fps;
    private int _accumulator;

    public bool NextFrameIsSkipped()
    {
        if (_fps is <= 0 or >= Normal) return false;

        _accumulator += _fps;
        if (_accumulator < Normal) return true;
        _accumulator -= Normal;
        return false;
    }
}

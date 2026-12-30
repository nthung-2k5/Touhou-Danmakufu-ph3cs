using System.Numerics;

namespace Danmakufu.Host;

/// <summary>The package's vertical text menu: up/down (with hold-repeat) moves, OK picks; the selected entry glows.</summary>
/// <example>
/// <code>
/// var menu = new TextMenu(["Start", "Replay", "Quit"], 260, 240);
/// int chosen;
/// while ((chosen = menu.Update()) &lt; 0) yield return Wait.Frame;
/// menu.Delete();
/// </code>
/// </example>
public sealed class TextMenu
{
    private readonly Text[] _items;
    private readonly Text[] _glows;
    private int _selected;
    private int _hold;
    private bool _armed;

    /// <summary>A menu of <paramref name="labels"/>, one under another from (<paramref name="x"/>, <paramref name="y"/>), <paramref name="pitch"/> pixels apart.</summary>
    public TextMenu(string[] labels, float x, float y, float pitch = 32)
    {
        _items = new Text[labels.Length];
        _glows = new Text[labels.Length];

        for (int i = 0; i < labels.Length; i++)
        {
            _items[i] = MakeText(labels[i], x, y + i * pitch, 20);
            _glows[i] = MakeText(labels[i], x, y + i * pitch, 20);
            _glows[i].BlendMode = BlendMode.AddRgb;
            _glows[i].DrawLayer = Layers.Default.MenuHighlight; // above its label, which it is added onto
            _glows[i].Visible = false;
        }
    }

    /// <summary>A menu-style text (bold, blue, white outline, on the "menu" layer) at (<paramref name="x"/>, <paramref name="y"/>).</summary>
    public static Text MakeText(string content, float x, float y, int size, int borderWidth = 2) => new()
    {
        Content = content,
        FontSize = size,
        FontBold = true,
        FontColorTop = new Rgb(128, 128, 255),
        FontColorBottom = new Rgb(64, 64, 255),
        FontBorderType = TextBorderType.Full,
        FontBorderColor = new Rgb(255, 255, 255),
        FontBorderWidth = borderWidth,
        DrawLayer = Layers.Default.Menu,
        Position = new Vector2(x, y),
    };

    /// <summary>One frame of input: the chosen index, or -1 while still choosing.</summary>
    public int Update()
    {
        // The key that opened the menu has to be let go of first
        KeyState ok = Actions.Ok.State;
        if (!_armed)
        {
            _armed = ok == KeyState.Free;
            return -1;
        }

        if (ok == KeyState.Push) return _selected;

        KeyState up = Actions.Up.State;
        KeyState down = Actions.Down.State;
        if (up == KeyState.Push) _selected--;
        else if (down == KeyState.Push) _selected++;
        else if (up == KeyState.Hold || down == KeyState.Hold)
        {
            _hold++;
            if (_hold == 30 || (_hold > 30 && _hold % 10 == 0)) _selected += up == KeyState.Hold ? -1 : 1;
        }
        else _hold = 0;

        _selected = (_selected % _items.Length + _items.Length) % _items.Length;

        for (int i = 0; i < _glows.Length; i++) _glows[i].Visible = i == _selected;
        return -1;
    }

    /// <summary>Deletes the menu's texts.</summary>
    public void Delete()
    {
        foreach (Text t in _items) t.Delete();
        foreach (Text t in _glows) t.Delete();
    }
}

/// <summary>
/// The arrow keys as a menu cursor: one step on the press, then (after a delay) a step every few frames while held. A single
/// counter serves all four directions, as in the original menus.
/// </summary>
/// <param name="delay">Frames held before it repeats.</param>
/// <param name="interval">Frames between repeats.</param>
/// <example>
/// <code>
/// var pad = new DirectionPad(delay: 20, interval: 6);
/// int column = 0;
/// while (!Actions.Ok.IsPressed)
/// {
///     column += pad.Update().X;   // -1, 0 or 1; repeats while the key is held
///     yield return Wait.Frame;
/// }
/// </code>
/// </example>
public sealed class DirectionPad(int delay = 20, int interval = 10)
{
    private static readonly (InputAction Action, int X, int Y)[] Directions =
        [(Actions.Up, 0, -1), (Actions.Down, 0, 1), (Actions.Left, -1, 0), (Actions.Right, 1, 0)];

    private int _hold;

    /// <summary>The step to take this frame, (0, 0) for none.</summary>
    public (int X, int Y) Update()
    {
        foreach ((InputAction action, int x, int y) in Directions)
        {
            KeyState state = action.State;
            if (state is not (KeyState.Push or KeyState.Hold)) continue;

            _hold++;
            bool fire = state == KeyState.Push || _hold == delay || (_hold > delay && _hold % interval == 0);
            return fire ? (x, y) : (0, 0);
        }

        _hold = 0;
        return (0, 0);
    }
}

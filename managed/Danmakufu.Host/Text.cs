using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>The outline drawn around the letters of a <see cref="Text"/> (the old <c>BORDER_*</c>).</summary>
public enum TextBorderType
{
    /// <summary>No outline (<c>BORDER_NONE</c>).</summary>
    None = 0,
    /// <summary>An outline all around (<c>BORDER_FULL</c>).</summary>
    Full = 1,
    /// <summary>The old drop shadow (<c>BORDER_SHADOW</c>); this engine draws it as <see cref="Full"/>.</summary>
    Shadow = 2,
}

/// <summary>
/// How a <see cref="Text"/> is aligned (the old <c>ALIGNMENT_*</c>): <see cref="Text.HorizontalAlignment"/> takes Left, Right and
/// Center, <see cref="Text.VerticalAlignment"/> Top, Bottom and Center.
/// </summary>
public enum TextAlignment
{
    /// <summary>Lines start at the left edge.</summary>
    Left = 0,
    /// <summary>Lines end at the right edge.</summary>
    Right = 1,
    /// <summary>Centred, across or down.</summary>
    Center = 2,
    /// <summary>The text starts at the top.</summary>
    Top = 3,
    /// <summary>The text ends at the bottom.</summary>
    Bottom = 4,
}

/// <summary>
/// Text drawn on screen (the old <c>ObjText_*</c> functions): <c>new Text { Content = "Spell Card", FontSize = 24 }</c>. Its look is
/// set by the <c>Font...</c> properties, its layout by <see cref="MaxWidth"/>, the pitches and the alignments; <see cref="TotalWidth"/>
/// and <see cref="TotalHeight"/> measure the result. <see cref="DanmakufuObject.SetTexture"/> does nothing on a text;
/// <see cref="DanmakufuObject.SetShader"/> works.
/// </summary>
public sealed partial class Text : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    /// <summary>ObjText_Create: makes an empty text.</summary>
    public Text() : base(Dnh_Text_Create()) { }

    /// <summary>ObjText_SetText: the text shown. (It is not called <c>Text</c>, the name of the class.) Empty at first.</summary>
    public string Content
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetText(Handle, value);
        }
    } = string.Empty;

    private string _fontFamily = "";

    /// <summary>
    /// The font family by name (the old <c>ObjText_SetFontType</c>): <c>text.FontFamily = "Yu Mincho";</c>. It is looked up among the fonts
    /// installed on the machine (the family's regular face; <see cref="FontBold"/> and <see cref="FontItalic"/> style it). A name that no
    /// installed font has changes nothing and the getter keeps returning the previous name: use <see cref="TrySetFontFamily"/> to find out.
    /// Empty until you set one, meaning the engine's own choice (MS Gothic where installed, otherwise a common Japanese or system font).
    /// Set it before <see cref="Content"/> or after, either way the text is laid out again. Fonts of other machines are not there, so a
    /// script that depends on a font should check, or name a few in turn.
    /// </summary>
    public string FontFamily
    {
        get => _fontFamily;
        set => TrySetFontFamily(value);
    }

    /// <summary>Sets <see cref="FontFamily"/>; false (the font is unchanged) if no installed font has that name.</summary>
    public bool TrySetFontFamily(string family)
    {
        if (Dnh_Text_SetFontFamily(Handle, family) == 0) return false;
        _fontFamily = family;
        return true;
    }

    /// <summary>ObjText_SetFontSize: the height of the letters, in pixels. 20 at first.</summary>
    public int FontSize
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontSize(Handle, value);
        }
    } = 20;

    /// <summary>ObjText_SetFontBold: draws the bold face of the font. False at first.</summary>
    public bool FontBold
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontBold(Handle, value ? 1 : 0);
        }
    }

    /// <summary>Draws the italic face of the font. False at first.</summary>
    public bool FontItalic
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontItalic(Handle, value ? 1 : 0);
        }
    }

    /// <summary>Underlines the text. False at first.</summary>
    public bool FontUnderline
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontUnderline(Handle, value ? 1 : 0);
        }
    }

    /// <summary>ObjText_SetFontColorTop: the colour at the top of each letter; it shades into <see cref="FontColorBottom"/> downwards. White at first.</summary>
    public Rgb FontColorTop
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontColorTop(Handle, value.R, value.G, value.B);
        }
    } = new(255, 255, 255);

    /// <summary>ObjText_SetFontColorBottom: the colour at the bottom of each letter. White at first.</summary>
    public Rgb FontColorBottom
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontColorBottom(Handle, value.R, value.G, value.B);
        }
    } = new(255, 255, 255);

    /// <summary>ObjText_SetFontBorderWidth: how thick the outline is, in pixels. 0 at first: an outline needs this and <see cref="FontBorderType"/>.</summary>
    public int FontBorderWidth
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontBorderWidth(Handle, value);
        }
    } = 0;

    /// <summary>ObjText_SetFontBorderType: the outline drawn around the letters. None at first.</summary>
    public TextBorderType FontBorderType
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontBorderType(Handle, (int)value);
        }
    } = TextBorderType.None;

    /// <summary>ObjText_SetFontBorderColor: the colour of the outline. White at first.</summary>
    public Rgb FontBorderColor
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontBorderColor(Handle, value.R, value.G, value.B);
        }
    } = new(255, 255, 255);

    /// <summary>ObjText_SetMaxWidth: the width, in pixels, at which a line wraps. 0 at first: no limit.</summary>
    public int MaxWidth
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetMaxWidth(Handle, value);
        }
    }

    /// <summary>ObjText_SetMaxHeight: the height, in pixels, past which lines are not drawn. 0 at first: no limit.</summary>
    public int MaxHeight
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetMaxHeight(Handle, value);
        }
    }

    /// <summary>ObjText_SetLinePitch: extra space between lines, in pixels. 4 at first.</summary>
    public float LinePitch
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetLinePitch(Handle, value);
        }
    } = 4f;

    /// <summary>ObjText_SetSidePitch: extra space between letters, in pixels. 0 at first.</summary>
    public float SidePitch
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetSidePitch(Handle, value);
        }
    }

    /// <summary>ObjText_SetFixedWidth: kept for old scripts; the layout does not use it yet (each letter has its own width). 0 at first.</summary>
    public float FixedWidth
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFixedWidth(Handle, value);
        }
    }

    /// <summary>ObjText_SetHorizontalAlignment: how lines sit in <see cref="MaxWidth"/>: <see cref="TextAlignment.Left"/>, <see cref="TextAlignment.Center"/> or <see cref="TextAlignment.Right"/>. Left at first.</summary>
    public TextAlignment HorizontalAlignment
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetHorizontalAlignment(Handle, (int)value);
        }
    } = TextAlignment.Left;

    /// <summary>ObjText_SetVerticalAlignment: how the text sits in <see cref="MaxHeight"/>: <see cref="TextAlignment.Top"/>, <see cref="TextAlignment.Center"/> or <see cref="TextAlignment.Bottom"/>. Top at first.</summary>
    public TextAlignment VerticalAlignment
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetVerticalAlignment(Handle, (int)value);
        }
    } = TextAlignment.Top;

    /// <summary>ObjText_SetSyntacticAnalysis: whether tags in the text such as <c>[r]</c> (a line break) and <c>[ruby rb="..." rt="..."]</c> are read as tags. True at first; false shows them as written.</summary>
    public bool SyntacticAnalysis
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetSyntacticAnalysis(Handle, value ? 1 : 0);
        }
    } = true;

    /// <summary>ObjText_SetVertexColor: a colour and alpha every letter is multiplied by, on top of the font colours. White and opaque at first.</summary>
    public Rgba VertexColor
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetVertexColor(Handle, value.R, value.G, value.B, value.A);
        }
    } = new(255, 255, 255, 255);

    /// <summary>
    /// ObjText_SetTransCenter: the point, in the text's own pixels, that it turns and scales about. Setting it turns
    /// <see cref="AutoTransCenter"/> off. 0, 0 at first.
    /// </summary>
    public System.Numerics.Vector2 TransCenter
    {
        get;
        set
        {
            field = value;
            AutoTransCenter = false;
            Dnh_Text_SetTransCenter(Handle, value.X, value.Y);
        }
    }

    /// <summary>ObjText_SetAutoTransCenter: turn and scale about the middle of the text. True at first.</summary>
    public bool AutoTransCenter
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetAutoTransCenter(Handle, value ? 1 : 0);
        }
    } = true;

    /// <summary>The lines of the laid-out text.</summary>
    public int LineCount => Dnh_Text_GetLineCount(Handle);

    /// <summary>ObjText_GetTextLengthCUL: how many glyphs line <paramref name="line"/> (from 0) has.</summary>
    public int GetLineLength(int line) => Dnh_Text_GetLineLength(Handle, line);

    /// <summary>ObjText_GetTotalWidth: the width of the laid-out text, in pixels.</summary>
    public int TotalWidth => Dnh_Text_GetTotalWidth(Handle);

    /// <summary>ObjText_GetTotalHeight: the height of the laid-out text, in pixels.</summary>
    public int TotalHeight => Dnh_Text_GetTotalHeight(Handle);
}

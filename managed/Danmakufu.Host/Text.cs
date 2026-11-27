using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>Mirrors danmakufu::TextBorderType (Graphics/DxText.hpp).</summary>
public enum TextBorderType
{
    None = 0,
    Full = 1,
    Shadow = 2,
}

/// <summary>
/// Mirrors danmakufu::TextAlignment (Graphics/DxText.hpp) - a single enum shared by both
/// <see cref="Text.HorizontalAlignment"/> (valid: Left/Right/Center) and
/// <see cref="Text.VerticalAlignment"/> (valid: Top/Bottom/Center).
/// </summary>
public enum TextAlignment
{
    Left = 0,
    Right = 1,
    Center = 2,
    Top = 3,
    Bottom = 4,
}

/// <summary>
/// Managed wrapper over <c>ObjText</c> - laid-out, glyph-cached text (Graphics/DxText.hpp/.cpp).
/// No texture-via-material support (unlike the primitive-backed types) since a Text renders one
/// Sprite2D per glyph internally, not a single owned RenderObject - <see cref="DanmakufuObject.SetTexture"/>
/// is a no-op here, but <see cref="DanmakufuObject.SetShader"/> still works (it routes through
/// DxScriptTextObject's own SetShader override). <see cref="TotalWidth"/>/<see cref="TotalHeight"/>
/// are the only properties on this whole object hierarchy backed by a real native getter rather
/// than a local cache, since the native side actually computes them from layout.
/// </summary>
public sealed partial class Text : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    public Text() : base(Dnh_Text_Create()) { }

    /// <summary>The displayed string (named Content because C# forbids a member named after its enclosing type).</summary>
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

    public int FontSize
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontSize(Handle, value);
        }
    } = 20;

    public bool FontBold
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontBold(Handle, value ? 1 : 0);
        }
    }

    public bool FontItalic
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontItalic(Handle, value ? 1 : 0);
        }
    }

    public bool FontUnderline
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontUnderline(Handle, value ? 1 : 0);
        }
    }

    public Rgb FontColorTop
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontColorTop(Handle, value.R, value.G, value.B);
        }
    } = new(255, 128, 128);

    public Rgb FontColorBottom
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontColorBottom(Handle, value.R, value.G, value.B);
        }
    } = new(255, 32, 32);

    public int FontBorderWidth
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontBorderWidth(Handle, value);
        }
    } = 2;

    public TextBorderType FontBorderType
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontBorderType(Handle, (int)value);
        }
    } = TextBorderType.None;

    public Rgb FontBorderColor
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFontBorderColor(Handle, value.R, value.G, value.B);
        }
    } = new(128, 255, 255);

    public int MaxWidth
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetMaxWidth(Handle, value);
        }
    }

    public int MaxHeight
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetMaxHeight(Handle, value);
        }
    }

    public float LinePitch
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetLinePitch(Handle, value);
        }
    } = 4f;

    public float SidePitch
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetSidePitch(Handle, value);
        }
    }

    public float FixedWidth
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetFixedWidth(Handle, value);
        }
    }

    public TextAlignment HorizontalAlignment
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetHorizontalAlignment(Handle, (int)value);
        }
    } = TextAlignment.Left;

    public TextAlignment VerticalAlignment
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetVerticalAlignment(Handle, (int)value);
        }
    } = TextAlignment.Top;

    public bool PermitCamera
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetPermitCamera(Handle, value ? 1 : 0);
        }
    } = true;

    public bool SyntacticAnalysis
    {
        get;
        set
        {
            field = value;
            Dnh_Text_SetSyntacticAnalysis(Handle, value ? 1 : 0);
        }
    } = true;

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
    /// <see cref="AutoTransCenter"/> off.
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

    /// <summary>ObjText_SetAutoTransCenter: turn and scale about the middle of the text (the default).</summary>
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

    /// <summary>Backed by a real native getter (post-layout measurement), unlike every other property on this class.</summary>
    public int TotalWidth => Dnh_Text_GetTotalWidth(Handle);

    /// <summary>Backed by a real native getter (post-layout measurement), unlike every other property on this class.</summary>
    public int TotalHeight => Dnh_Text_GetTotalHeight(Handle);
}

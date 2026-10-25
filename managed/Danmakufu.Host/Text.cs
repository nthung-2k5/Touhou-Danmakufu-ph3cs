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
public sealed partial class Text : DanmakufuObject
{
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

    /// <summary>Backed by a real native getter (post-layout measurement), unlike every other property on this class.</summary>
    public int TotalWidth => Dnh_Text_GetTotalWidth(Handle);

    /// <summary>Backed by a real native getter (post-layout measurement), unlike every other property on this class.</summary>
    public int TotalHeight => Dnh_Text_GetTotalHeight(Handle);
}

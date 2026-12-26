using System;
using System.IO;

namespace Danmakufu.Analyzers.Assets;

/// <summary>The size of a picture, from the first bytes of its file.</summary>
internal readonly record struct ImageSize(int Width, int Height)
{
    /// <summary>The size of a .png or .bmp file; null for another kind of file, or one that cannot be read.</summary>
    public static ImageSize? Of(string file)
    {
        string extension = Path.GetExtension(file);
        if (!extension.Equals(".png", StringComparison.OrdinalIgnoreCase) && !extension.Equals(".bmp", StringComparison.OrdinalIgnoreCase)) return null;

        var bytes = new byte[26];
        try
        {
            // A generator is to read its AdditionalText and not the disk, but that only gives text, and a picture is not text. The file
            // is one of the compiler's inputs all the same, so a build after it changed runs the generator again.
#pragma warning disable RS1035
            using FileStream stream = File.OpenRead(file);
#pragma warning restore RS1035
            for (int read = 0; read < bytes.Length;)
            {
                int count = stream.Read(bytes, read, bytes.Length - read);
                if (count == 0) return null;
                read += count;
            }
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException or ArgumentException or NotSupportedException)
        {
            return null;
        }
        return Of(bytes);
    }

    private static ImageSize? Of(byte[] b)
    {
        // PNG: the signature, then the IHDR chunk with the width and height, high byte first
        if (b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G' && b[12] == 'I' && b[13] == 'H' && b[14] == 'D' && b[15] == 'R')
        {
            return Checked((b[16] << 24) | (b[17] << 16) | (b[18] << 8) | b[19], (b[20] << 24) | (b[21] << 16) | (b[22] << 8) | b[23]);
        }
        // BMP with a BITMAPINFOHEADER or later: low byte first, the height negative when the rows go down
        if (b[0] == 'B' && b[1] == 'M' && b[14] >= 40)
        {
            int height = b[22] | (b[23] << 8) | (b[24] << 16) | (b[25] << 24);
            return Checked(b[18] | (b[19] << 8) | (b[20] << 16) | (b[21] << 24), height == int.MinValue ? 0 : Math.Abs(height));
        }
        return null;
    }

    private static ImageSize? Checked(int width, int height) => width > 0 && height > 0 ? new ImageSize(width, height) : null;
}

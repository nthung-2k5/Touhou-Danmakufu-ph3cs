using System.Globalization;
using System.Text;
using System.Text.RegularExpressions;

namespace MqoToObj;

/// <summary>
/// A text .mqo reader (Metasequoia format 1.0: materials, objects with vertices and faces of three or more corners, one UV
/// pair per face corner) and a Wavefront .obj writer. Only what the game's models use is handled: no mirroring, lathe or
/// patches. An object's own scale, rotation and translation lines are applied.
/// </summary>
public static partial class Program
{
    private sealed class Material
    {
        public string Name = "";
        public float R = 1, G = 1, B = 1, A = 1;
        public string? Texture;
    }

    private sealed class Face
    {
        public int[] Vertices = [];
        public float[] Uv = [];
        public int Material = -1;
    }

    private sealed class Obj
    {
        public string Name = "";
        public List<(float X, float Y, float Z)> Vertices = [];
        public List<Face> Faces = [];
        public float[] Scale = [1, 1, 1], Rotation = [0, 0, 0], Translation = [0, 0, 0];
        public bool Visible = true;
    }

    [GeneratedRegex("""^"(?<name>[^"]*)"(?<rest>.*)$""")]
    private static partial Regex MaterialLine();

    [GeneratedRegex("""col\(([^)]*)\)""")]
    private static partial Regex ColorField();

    [GeneratedRegex("""tex\("([^"]*)"\)""")]
    private static partial Regex TextureField();

    [GeneratedRegex(@"V\(([^)]*)\)")]
    private static partial Regex VField();

    [GeneratedRegex(@"M\((\d+)\)")]
    private static partial Regex MField();

    [GeneratedRegex(@"UV\(([^)]*)\)")]
    private static partial Regex UvField();

    public static int Main(string[] args)
    {
        if (args.Length is < 1 or > 2)
        {
            Console.Error.WriteLine("usage: MqoToObj <input.mqo | input folder> [<output.obj | output folder>]");
            return 2;
        }

        Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);

        if (Directory.Exists(args[0]))
        {
            // directory mode: every .mqo below the input folder, written below the output folder with the same relative path
            string outDir = args.Length == 2 ? args[1] : args[0];
            foreach (string file in Directory.EnumerateFiles(args[0], "*.mqo", SearchOption.AllDirectories))
            {
                string target = Path.ChangeExtension(Path.Combine(outDir, Path.GetRelativePath(args[0], file)), ".obj");
                if (File.Exists(target) && File.GetLastWriteTimeUtc(target) >= File.GetLastWriteTimeUtc(file)) continue;
                Convert(file, target);
                Console.WriteLine($"{file} -> {target}");
            }
            return 0;
        }

        Convert(args[0], args.Length == 2 ? args[1] : Path.ChangeExtension(args[0], ".obj"));
        return 0;
    }

    private static void Convert(string input, string output)
    {
        (List<Material> materials, List<Obj> objects) = Read(File.ReadAllLines(input, Encoding.GetEncoding(932)));
        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(output))!);
        Write(output, materials, objects);
    }

    private static float F(string s) => float.Parse(s, CultureInfo.InvariantCulture);

    private static float[] Floats(string s) => s.Split(' ', StringSplitOptions.RemoveEmptyEntries).Select(F).ToArray();

    private static (List<Material>, List<Obj>) Read(string[] lines)
    {
        var materials = new List<Material>();
        var objects = new List<Obj>();
        Obj? current = null;

        for (int i = 0; i < lines.Length; i++)
        {
            string line = lines[i].Trim();

            if (line.StartsWith("Material ", StringComparison.Ordinal))
            {
                for (i++; i < lines.Length && lines[i].Trim() != "}"; i++)
                {
                    Match m = MaterialLine().Match(lines[i].Trim());
                    if (!m.Success) continue;

                    var material = new Material { Name = m.Groups["name"].Value };
                    string rest = m.Groups["rest"].Value;
                    if (ColorField().Match(rest) is { Success: true } c && Floats(c.Groups[1].Value) is { Length: >= 3 } col)
                    {
                        material.R = col[0];
                        material.G = col[1];
                        material.B = col[2];
                        if (col.Length > 3) material.A = col[3];
                    }
                    if (TextureField().Match(rest) is { Success: true } t) material.Texture = t.Groups[1].Value;
                    materials.Add(material);
                }
            }
            else if (line.StartsWith("Object ", StringComparison.Ordinal))
            {
                current = new Obj { Name = line.Split('"')[1] };
                objects.Add(current);
            }
            else if (current is not null && line.StartsWith("vertex ", StringComparison.Ordinal))
            {
                for (i++; i < lines.Length && lines[i].Trim() != "}"; i++)
                {
                    float[] v = Floats(lines[i]);
                    current.Vertices.Add((v[0], v[1], v[2]));
                }
            }
            else if (current is not null && line.StartsWith("face ", StringComparison.Ordinal))
            {
                for (i++; i < lines.Length && lines[i].Trim() != "}"; i++)
                {
                    string face = lines[i].Trim();
                    Match v = VField().Match(face);
                    if (!v.Success) continue;

                    current.Faces.Add(new Face
                    {
                        Vertices = v.Groups[1].Value.Split(' ', StringSplitOptions.RemoveEmptyEntries).Select(int.Parse).ToArray(),
                        Material = MField().Match(face) is { Success: true } m ? int.Parse(m.Groups[1].Value) : -1,
                        Uv = UvField().Match(face) is { Success: true } uv ? Floats(uv.Groups[1].Value) : [],
                    });
                }
            }
            else if (current is not null)
            {
                string[] parts = line.Split(' ', StringSplitOptions.RemoveEmptyEntries);
                if (parts.Length == 0) continue;
                switch (parts[0])
                {
                    case "scale" when parts.Length == 4: current.Scale = Floats(string.Join(' ', parts[1..])); break;
                    case "rotation" when parts.Length == 4: current.Rotation = Floats(string.Join(' ', parts[1..])); break;
                    case "translation" when parts.Length == 4: current.Translation = Floats(string.Join(' ', parts[1..])); break;
                    case "visible" when parts.Length == 2: current.Visible = parts[1] != "0"; break;
                }
            }
        }

        return (materials, objects);
    }

    // The object's own transform: scale, then rotation (Metasequoia: head = Y, pitch = X, bank = Z, in that order), then move.
    private static (float, float, float) Transform(Obj o, (float X, float Y, float Z) v)
    {
        float x = v.X * o.Scale[0], y = v.Y * o.Scale[1], z = v.Z * o.Scale[2];
        if (o.Rotation.Any(r => r != 0))
        {
            const float d = MathF.PI / 180;
            float head = o.Rotation[0] * d, pitch = o.Rotation[1] * d, bank = o.Rotation[2] * d;
            (x, z) = (x * MathF.Cos(head) + z * MathF.Sin(head), -x * MathF.Sin(head) + z * MathF.Cos(head));
            (y, z) = (y * MathF.Cos(pitch) - z * MathF.Sin(pitch), y * MathF.Sin(pitch) + z * MathF.Cos(pitch));
            (x, y) = (x * MathF.Cos(bank) - y * MathF.Sin(bank), x * MathF.Sin(bank) + y * MathF.Cos(bank));
        }
        return (x + o.Translation[0], y + o.Translation[1], z + o.Translation[2]);
    }

    private static string N(float v) => v.ToString("0.#####", CultureInfo.InvariantCulture);

    private static string MaterialName(Material m, int index) => $"{index}_{Regex.Replace(m.Name, @"\s+", "_")}";

    private static void Write(string output, List<Material> materials, List<Obj> objects)
    {
        string mtlName = Path.GetFileNameWithoutExtension(output) + ".mtl";

        var mtl = new StringBuilder();
        for (int i = 0; i < materials.Count; i++)
        {
            Material m = materials[i];
            mtl.AppendLine($"newmtl {MaterialName(m, i)}");
            mtl.AppendLine($"Kd {N(m.R)} {N(m.G)} {N(m.B)}");
            mtl.AppendLine("Ka 1 1 1");
            mtl.AppendLine("Ks 0 0 0");
            mtl.AppendLine($"d {N(m.A)}");
            if (m.Texture is not null) mtl.AppendLine($"map_Kd {m.Texture.Replace('\\', '/')}");
            mtl.AppendLine();
        }
        File.WriteAllText(Path.Combine(Path.GetDirectoryName(Path.GetFullPath(output))!, mtlName), mtl.ToString());

        var obj = new StringBuilder();
        obj.AppendLine($"mtllib {mtlName}");
        int vertexBase = 1, uvBase = 1, objectNumber = 1;
        foreach (Obj o in objects.Where(o => o.Visible))
        {
            obj.AppendLine($"o object{objectNumber++}"); // (the names are Japanese; the engine does not need them)
            foreach (var v in o.Vertices)
            {
                (float x, float y, float z) = Transform(o, v);
                obj.AppendLine($"v {N(x)} {N(y)} {N(z)}");
            }

            var uvLines = new StringBuilder();
            var faceLines = new StringBuilder();
            int uvCount = 0, lastMaterial = -2;
            foreach (Face f in o.Faces.OrderBy(f => f.Material))
            {
                if (f.Material != lastMaterial)
                {
                    lastMaterial = f.Material;
                    faceLines.AppendLine(f.Material >= 0 && f.Material < materials.Count ? $"usemtl {MaterialName(materials[f.Material], f.Material)}" : "usemtl off");
                }

                var corners = new List<string>();
                for (int k = 0; k < f.Vertices.Length; k++)
                {
                    // Metasequoia's v runs down the picture, Wavefront's up
                    uvLines.AppendLine(k * 2 + 1 < f.Uv.Length ? $"vt {N(f.Uv[k * 2])} {N(1 - f.Uv[k * 2 + 1])}" : "vt 0 0");
                    corners.Add($"{vertexBase + f.Vertices[k]}/{uvBase + uvCount++}");
                }

                // Metasequoia lists a face clockwise; Wavefront wants counter-clockwise
                corners.Reverse();
                faceLines.AppendLine("f " + string.Join(' ', corners));
            }

            obj.Append(uvLines).Append(faceLines);
            vertexBase += o.Vertices.Count;
            uvBase += uvCount;
        }
        File.WriteAllText(output, obj.ToString());
    }
}

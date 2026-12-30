using System.Numerics;
namespace Danmakufu.Host;

/// <summary>
/// The package's replay screens: picking a saved replay to watch (ExRumia_Package_ReplaySelectScene.txt) and saving the
/// run that just ended (Default_ReplaySaveScene.txt) - choosing a slot, then entering a name on a character grid.
/// </summary>
/// <example>
/// <code>
/// ReplayFile? picked = null;
/// yield return ReplayScenes.Select(new ReplayStore("MyGame"), ScriptDirectory + "menu.png", file =&gt; picked = file);
/// if (picked != null) StartStage(new StageOne(), picked.Stages[0]);
/// </code>
/// </example>
public static class ReplayScenes
{
    // ----------------------------------------------------------------------------------------------------------------
    // Replay selection
    // ----------------------------------------------------------------------------------------------------------------

    /// <summary>Lists the saved replays; <paramref name="result"/> gets the chosen one, or null when cancelled.</summary>
    public static IEnumerable<Yield> Select(ReplayStore store, string background, Action<ReplayFile?> result)
    {
        const int perPage = 20;

        List<ReplayFile> list = store.LoadAll();
        Sprite2D image = Dim(background);
        Text header = TextMenu.MakeText("リプレイ選択", 16, 16, 24);

        var rows = new Text[perPage];
        for (int i = 0; i < perPage; i++) rows[i] = TextMenu.MakeText("", 32, 64 + 16 * i, 14, borderWidth: 1);
        Text glow = TextMenu.MakeText("", 32, 64, 14, borderWidth: 1);
        glow.BlendMode = BlendMode.AddRgb;

        Text empty = TextMenu.MakeText(list.Count == 0 ? "No Data" : "", 32, 64, 14, borderWidth: 1);

        int pageMax = Math.Max((list.Count - 1) / perPage, 0);
        int page = 0, cursor = 0;
        string shown = "";

        void ShowPage()
        {
            for (int i = 0; i < perPage; i++)
            {
                int index = page * perPage + i;
                rows[i].Content = index < list.Count ? Describe(list[index]) : "";
            }
        }
        ShowPage();

        // The key that brought us here has to be let go of first
        while (!Actions.Ok.IsFree) yield return Wait.Frame;

        var pad = new DirectionPad(20, 5);
        ReplayFile? chosen = null;
        while (true)
        {
            int onPage = list.Count == 0 ? 0 : page == pageMax ? list.Count - page * perPage : perPage;

            if (Actions.Ok.IsPressed && onPage > 0)
            {
                chosen = list[page * perPage + cursor];
                break;
            }
            if (Actions.Cancel.IsPressed) break;

            (int dx, int dy) = pad.Update();
            cursor += dy;
            if (dx != 0)
            {
                page += dx;
                if (page < 0) page = pageMax;
                else if (page > pageMax) page = 0;
                ShowPage();
                onPage = list.Count == 0 ? 0 : page == pageMax ? list.Count - page * perPage : perPage;
            }

            if (onPage > 0)
            {
                if (cursor < 0) cursor = onPage - 1;
                else if (cursor >= onPage) cursor = 0;
            }
            else cursor = 0;

            // The glow repeats the selected row
            glow.Visible = onPage > 0;
            if (onPage > 0)
            {
                glow.Position = new Vector2(32, 64 + 16 * cursor);
                string text = rows[cursor].Content;
                if (text != shown) glow.Content = shown = text;
            }

            yield return Wait.Frame;
        }

        result(chosen);

        foreach (Text row in rows) row.Delete();
        glow.Delete();
        empty.Delete();
        header.Delete();
        image.Delete();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Saving
    // ----------------------------------------------------------------------------------------------------------------

    private static readonly string[] CharRows =
    [
        "ABCDEFGHIJKLMNOP",
        "QRSTUVWXYZ.,:;_@",
        "abcdefghijklmnop",
        "qrstuvwxyz+-/*=%",
        "0123456789!?'\"$",
        "(){}[]<>&#|~^  ",
    ];

    // Same cells, full width, as the original draws them; the last cell is the "end" button
    private static readonly string[] ViewRows =
    [
        "ＡＢＣＤＥＦＧＨＩＪＫＬＭＮＯＰ",
        "ＱＲＳＴＵＶＷＸＹＺ．，：；＿＠",
        "ａｂｃｄｅｆｇｈｉｊｋｌｍｎｏｐ",
        "ｑｒｓｔｕｖｗｘｙｚ＋－／＊＝％",
        "０１２３４５６７８９！？’”＄",
        "（）｛｝［］＜＞＆＃｜～＾　　",
    ];

    private const int GridColumns = 16;
    private const int MaxName = 8;

    /// <summary>Asks for a slot and a name and stores <paramref name="file"/> there. Cancel on the slot list saves nothing, and so does
    /// a file that cannot be saved (<see cref="ReplayFile.CanSave"/>: a stage of it was continued).</summary>
    public static IEnumerable<Yield> Save(ReplayStore store, string background, ReplayFile file)
    {
        if (!file.CanSave) yield break;

        const int perPage = 10;
        int slotCount = ReplayStore.LastIndex - ReplayStore.FirstIndex + 1;
        int pageMax = Math.Max((slotCount - 1) / perPage, 1);
        int lastPageCount = slotCount / perPage; // the last page is not full

        Sprite2D image = Dim(background);

        // ---- slot selection ----
        var existing = new Dictionary<int, ReplayFile?>();
        for (int i = ReplayStore.FirstIndex; i <= ReplayStore.LastIndex; i++) existing[i] = store.Load(i);

        var rows = new Text[perPage];
        for (int i = 0; i < perPage; i++) rows[i] = TextMenu.MakeText("", 64, 64 + 30 * i, 18);
        Text glow = TextMenu.MakeText("", 64, 64, 18);
        glow.BlendMode = BlendMode.AddRgb;

        int page = 0, cursor = 0;
        string shown = "";

        void ShowPage()
        {
            for (int i = 0; i < perPage; i++)
            {
                int index = page * perPage + i + 1;
                rows[i].Visible = !(page == pageMax && i >= lastPageCount);
                rows[i].Content = index <= ReplayStore.LastIndex
                    ? $"{index:00} " + (existing[index] is { } f ? Describe(f, withPlayer: false) : "No Data")
                    : "";
            }
        }
        ShowPage();

        while (!Actions.Ok.IsFree) yield return Wait.Frame;

        var pad = new DirectionPad(20, 10);
        int slot = 0;
        while (slot == 0)
        {
            int onPage = page == pageMax ? lastPageCount : perPage;

            if (Actions.Ok.IsPressed)
            {
                slot = page * perPage + cursor + 1;
                break;
            }
            if (Actions.Cancel.IsPressed) break;

            (int dx, int dy) = pad.Update();
            cursor += dy;
            if (dx != 0)
            {
                page += dx;
                if (page < 0) page = pageMax;
                else if (page > pageMax) page = 0;
                ShowPage();
                onPage = page == pageMax ? lastPageCount : perPage;
            }
            if (cursor < 0) cursor = onPage - 1;
            else if (cursor >= onPage) cursor = 0;

            glow.Position = new Vector2(64, 64 + 30 * cursor);
            string text = rows[cursor].Content;
            if (text != shown) glow.Content = shown = text;

            yield return Wait.Frame;
        }

        foreach (Text row in rows) row.Delete();
        glow.Delete();

        // ---- name entry ----
        if (slot != 0)
        {
            string name = "";
            Text nameText = TextMenu.MakeText("", 160, 96, 28);
            Text caret = TextMenu.MakeText("_", 160, 96, 28);
            Text hint = TextMenu.MakeText("名前を入力", 120, 160, 18);

            var cells = new Text[CharRows.Length, GridColumns];
            for (int y = 0; y < CharRows.Length; y++)
            {
                for (int x = 0; x < GridColumns; x++)
                {
                    string view = x < ViewRows[y].Length ? ViewRows[y][x].ToString() : "";
                    if (y == CharRows.Length - 1 && x == GridColumns - 1) view = "終了";
                    cells[y, x] = TextMenu.MakeText(view, 120 + x * 24, 200 + y * 24, 22);
                }
            }
            Text cellGlow = TextMenu.MakeText(cells[0, 0].Content, 120, 200, 22);
            cellGlow.BlendMode = BlendMode.AddRgb;

            int cx = 0, cy = 0;
            while (!Actions.Ok.IsFree) yield return Wait.Frame;

            var cellPad = new DirectionPad(20, 10);
            bool done = false;
            while (!done)
            {
                if (Actions.Ok.IsPressed)
                {
                    if (cx == GridColumns - 1 && cy == CharRows.Length - 1)
                    {
                        // The end button: an empty name becomes "No Name" and has to be confirmed once more
                        if (name.Length == 0) name = "No Name";
                        else done = true;
                    }
                    else if (name.Length < MaxName)
                    {
                        char ch = cx < CharRows[cy].Length ? CharRows[cy][cx] : ' ';
                        name += ch;
                    }
                }
                if (Actions.Cancel.IsPressed && name.Length > 0) name = name[..^1];

                if (nameText.Content != name) nameText.Content = name;
                caret.Visible = name.Length < MaxName;
                caret.Position = new Vector2(160 + name.Length * 17, 96);

                (int dx, int dy) = cellPad.Update();
                cx = (cx + dx + GridColumns) % GridColumns;
                cy = (cy + dy + CharRows.Length) % CharRows.Length;
                cellGlow.Position = new Vector2(120 + cx * 24, 200 + cy * 24);
                if (cellGlow.Content != cells[cy, cx].Content) cellGlow.Content = cells[cy, cx].Content;

                yield return Wait.Frame;
            }

            file.UserName = name;
            file.Date = DateTime.Now;
            store.Save(file, slot);

            foreach (Text cell in cells) cell.Delete();
            cellGlow.Delete();
            nameText.Delete();
            caret.Delete();
            hint.Delete();
        }

        image.Delete();
    }

    // ----------------------------------------------------------------------------------------------------------------

    private static string Describe(ReplayFile file, bool withPlayer = true)
    {
        string text = $"{file.Index:00} {file.UserName,-8} {file.Date:yyyy/MM/dd HH:mm} {file.TotalScore:000000000000}";
        if (withPlayer) text += $" {file.PlayerName,-8}";
        return text;
    }

    // The picture behind a screen, dimmed (the originals dim the screen they came from). With no picture the layer's own
    // backdrop (the stage's last frame) is dimmed instead.
    private static Sprite2D Dim(string background)
    {
        var image = new Sprite2D { DrawLayer = Layers.Default.Overlay };
        image.DestRect = new RectF(0, 0, 640, 480);

        if (background.Length > 0)
        {
            image.DrawLayer = Layers.Default.Backdrop;
            image.Alpha = 64;
            image.SetTexture(background);
            image.SourceRect = new RectF(0, 0, 640, 480);
        }
        else
        {
            image.Color = new Rgb(0, 0, 0);
            image.Alpha = 191;
        }
        return image;
    }
}

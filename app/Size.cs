using System.Drawing.Drawing2D;

namespace Subline;

/// <summary>
/// Window size: the face is laid out at 760 x 470 and drawn at any size, so the person can fit it beside a DAW.
/// A SIZE chip in the header steps through fixed zooms (left click bigger, right click smaller),
/// Ctrl + / Ctrl - / Ctrl 0 do the same from the keyboard, dragging an edge sizes it freely,
/// a corner grip shows where to drag, and the last size is remembered.
/// </summary>
public sealed partial class MainForm
{
    public static readonly int[] SizeSteps = { 60, 75, 90, 100, 115, 130, 150, 175, 200, 250 };
    static string SizeFile => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "EightFoldAudio", "size.txt");
    bool sizeRestored;

    /// <summary>The zoom the window is drawn at now, in percent of the 760 x 470 layout.</summary>
    int ZoomPercent => (int)Math.Round(Math.Min(ClientSize.Width / W, ClientSize.Height / H) * 100);

    void SetZoom(int percent)
    {
        if (WindowState != FormWindowState.Normal) WindowState = FormWindowState.Normal;
        var wa = Screen.FromControl(this).WorkingArea;
        float s = percent / 100f;
        // never bigger than the screen, never smaller than readable
        s = Math.Min(s, Math.Min((wa.Width - 16) / W, (wa.Height - 40) / H));
        s = Math.Max(s, MinZoom / 100f);
        var before = Bounds;
        ClientSize = new Size((int)Math.Round(W * s), (int)Math.Round(H * s));
        // keep it on screen, anchored at its top-left where possible
        int x = Math.Clamp(before.X, wa.Left, Math.Max(wa.Left, wa.Right - Width));
        int y = Math.Clamp(before.Y, wa.Top, Math.Max(wa.Top, wa.Bottom - Height));
        Location = new Point(x, y);
        status = $"Size {ZoomPercent}% · {ClientSize.Width} × {ClientSize.Height} · drag an edge or use Ctrl + / Ctrl − to fit your DAW";
        SaveSize();
        Invalidate();
    }

    const int MinZoom = 60;

    void StepZoom(int dir)
    {
        int cur = ZoomPercent;
        int next = dir > 0 ? SizeSteps.FirstOrDefault(p => p > cur + 1, SizeSteps[^1])
                           : SizeSteps.LastOrDefault(p => p < cur - 1, SizeSteps[0]);
        SetZoom(next);
    }

    void RestoreSize()
    {
        sizeRestored = true;
        try
        {
            if (!File.Exists(SizeFile)) return;
            var parts = File.ReadAllText(SizeFile).Trim().Split(',');
            if (parts.Length < 2 || !int.TryParse(parts[0], out int w) || !int.TryParse(parts[1], out int h)) return;
            var wa = Screen.PrimaryScreen?.WorkingArea ?? new Rectangle(0, 0, 1600, 900);
            w = Math.Clamp(w, (int)(W * MinZoom / 100f), wa.Width); h = Math.Clamp(h, (int)(H * MinZoom / 100f), wa.Height);
            ClientSize = new Size(w, h);
            if (parts.Length >= 4 && int.TryParse(parts[2], out int x) && int.TryParse(parts[3], out int y)
                && wa.IntersectsWith(new Rectangle(x, y, w, h)))
            { StartPosition = FormStartPosition.Manual; Location = new Point(x, y); }
        }
        catch { }
    }

    void SaveSize()
    {
        if (shotPath != null || !sizeRestored || WindowState != FormWindowState.Normal) return;
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(SizeFile));
            File.WriteAllText(SizeFile, $"{ClientSize.Width},{ClientSize.Height},{Location.X},{Location.Y}");
        }
        catch { }
    }

    protected override void OnResizeEnd(EventArgs e) { base.OnResizeEnd(e); SaveSize(); }

    /// <summary>The SIZE chip: − and + either side of the zoom, left of the loop info at the top right.</summary>
    void DrawSizeChip(Graphics g, float rightEdge)
    {
        using var f = F(7.5f, true);
        string label = $"SIZE {ZoomPercent}%";
        float tw = SpacedWidth(g, label, f, .08f);
        var r = new RectangleF(rightEdge - tw - 34, 7, tw + 34, 15);
        var minus = new RectangleF(r.X, r.Y, 13, r.Height);
        var plus = new RectangleF(r.Right - 13, r.Y, 13, r.Height);
        buttons["size:-"] = minus; buttons["size:+"] = plus; buttons["size:name"] = new RectangleF(minus.Right, r.Y, plus.X - minus.Right, r.Height);
        bool hv = r.Contains(mouse);
        using (var p = Round(r, 3))
        {
            using var br = new SolidBrush(A(Ink, .6)); g.FillPath(br, p);
            using var pen = new Pen(hv ? A(Accent, .55) : Edge); g.DrawPath(pen, p);
        }
        using (var pen = new Pen(A(Edge, 1))) { g.DrawLine(pen, minus.Right, r.Y + 3, minus.Right, r.Bottom - 3); g.DrawLine(pen, plus.X, r.Y + 3, plus.X, r.Bottom - 3); }
        foreach (var (b, sign) in new[] { (minus, -1), (plus, 1) })
        {
            bool bh = b.Contains(mouse);
            using var pen = new Pen(bh ? Accent : TextC, 1.3f) { StartCap = LineCap.Round, EndCap = LineCap.Round };
            float cx = b.X + b.Width / 2, cy = b.Y + b.Height / 2;
            g.DrawLine(pen, cx - 3, cy, cx + 3, cy);
            if (sign > 0) g.DrawLine(pen, cx, cy - 3, cx, cy + 3);
        }
        Spaced(g, label, f, hv ? TextC : Dim, minus.Right + (plus.X - minus.Right) / 2, r.Y + 3, .08f);
    }

    /// <summary>A corner grip in the bottom right, drawn in window pixels so it stays the same size at any zoom.</summary>
    void DrawGrip(Graphics g, Size size)
    {
        var st = g.Save();
        g.ResetTransform();
        using var pen = new Pen(A(Dim, .55), 1.2f);
        float x = size.Width - 4, y = size.Height - 4;
        for (int i = 1; i <= 3; ++i) g.DrawLine(pen, x - i * 4, y, x, y - i * 4);
        g.Restore(st);
    }

    bool SizeKey(KeyEventArgs e)
    {
        if (!e.Control) return false;
        if (e.KeyCode is Keys.Oemplus or Keys.Add) { StepZoom(1); return true; }
        if (e.KeyCode is Keys.OemMinus or Keys.Subtract) { StepZoom(-1); return true; }
        if (e.KeyCode is Keys.D0 or Keys.NumPad0) { SetZoom(100); return true; }
        return false;
    }
}
